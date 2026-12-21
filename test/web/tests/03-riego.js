// Riego: pantalla y programa de riego, pausa y reanudación, presostato.

  await test("diseño: agregar control, virtual y regla resalta el nuevo ítem", async () => {
    for (const pantalla of ["controladores", "reglas", "dispositivos"]) {
      await abrir(pantalla);
      if (pantalla === "dispositivos") await clic($$("button", tarjeta("Sensores virtuales")).find((b) => b.textContent === "Agregar sensor virtual"));
      else await agregarParaTest(pantalla === "reglas" ? "Agregar regla" : "Agregar ambiente");
      assert($(".added"), "sin resaltado en " + pantalla);
      if (pantalla === "dispositivos") {
        assert($(".added", tarjeta("Sensores virtuales")), "sin resaltado de virtual");
      }
    }
  });

  await test("diseño: cada 'Agregar' resalta el ítem nuevo y lo lleva a la vista", async () => {
    const enVista = (el) => { const r = el.getBoundingClientRect(); return r.top >= 50 && r.top < innerHeight - 40; };  // su comienzo se ve, debajo de la cabecera
    await abrir("controladores");
    window.scrollTo(0, document.documentElement.scrollHeight);
    const antes = $$("#app .card[data-control]").length;
    await agregarParaTest("Agregar ambiente");
    const nueva = $(".added");
    assert(nueva && $$("#app .card[data-control]").length === antes + 1, "no resaltó el control nuevo");
    await until(() => enVista(nueva), "que el control nuevo quede a la vista");
    await abrir("reglas");
    window.scrollTo(0, document.documentElement.scrollHeight);
    await agregarParaTest("Agregar regla");
    const regla = $(".added");
    assert(regla, "no resaltó la regla nueva");
    await until(() => enVista(regla), "que la regla nueva quede a la vista");
    await conReglas([REGLA], async () => {
      await abrir("reglas");
      const card = reglaCard(), b = $$("button", card).find((x) => x.textContent === "Agregar acción");
      b.click();
      const parte = $(".added", card);
      assert(parte && parte !== card, "no resaltó la acción nueva");
      await until(() => enVista(parte), "que la acción nueva quede a la vista");
    });
  });

  await test("riego: Regar no ofrece Deshacer y orden fallida muestra error sin Deshacer", () => conRiegoOrdenes(async (llamadas) => {
    const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
    await escribir(campo(ahora, "Zona"), 1);
    await escribir(campo(ahora, "Cantidad"), 3);
    await clic($$("button", ahora).find((b) => b.textContent === "Regar 3 min"));
    await until(() => $$(".toast").some((t) => t.textContent.includes("Riego de 3 min pedido")), "el aviso de Regar");
    assert(!$$(".toast button").some((b) => b.textContent === "Deshacer"), "Regar ofrece Deshacer");
    assert(!llamadas.some((l) => l.path === "irrigate/stop"), "Regar mando stop: " + JSON.stringify(llamadas));
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/manual") ? Promise.resolve(new Response('{"error":"salida pausada por atajo"}', {status: 409})) : f0(u, o);
    try {
      await order("riego/zona1", "manual", {output: "riego/zona1", on: true, minutes: 30}, () => api("auto", {output: "riego/zona1"}), () => api("state"));
      assert($$(".toast").some((t) => t.textContent === "salida pausada por atajo"), "ocultó error");
      assert(!$$(".toast button").length, "Deshacer para orden rechazada");
    } finally { window.fetch = f0; }
  }));

  await test("riego: Parar no ofrece Deshacer ni relanza la corrida", () =>
    conRiegoOrdenes(async (llamadas) => {
      const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
      await clic($$("button", ahora).find((b) => b.textContent === "Parar riego"));
      await until(() => $$(".toast").some((t) => t.textContent.includes("Parada pedida")), "el aviso de Parar");
      assert(!$$(".toast button").some((b) => b.textContent === "Deshacer"), "Parar ofrece Deshacer");
      await sleep(150);
      assert(llamadas.length === 1 && llamadas[0].path === "irrigate/stop", "Parar mando otra orden: " + JSON.stringify(llamadas));
    }, (fx) => { fx.irrigation = {...fx.irrigation, running: true, zone: 3, stage: "pumping", remaining_s: 200, last: {zone: 1, minutes: 5}, minutes: 4}; }));

  for (const [stage, label, route] of [["pumping", "Pausar", "pause"], ["paused", "Reanudar", "resume"]]) {
    await test("irrigation uncertain: " + route + " consulta estado sin repetir el POST", async () => {
      const ms0 = STATE_MS;
      STATE_MS = 60000; // El sondeo periódico no puede simular la consulta causada por el resultado incierto.
      try {
        await conEstado((fx) => {
          fx.irrigation = {...fx.irrigation, running: true, zone: 1, stage, remaining_s: 120, minutes: 5, queue: []};
        }, async () => {
          const f0 = window.fetch, sequence = [];
          window.fetch = (u, o) => {
            const path = String(u).split("/cp/api/")[1] || "";
            if (o?.method === "POST" && path === "irrigate/" + route) {
              sequence.push("post");
              return Promise.resolve(new Response('{"ok":false,"error":"resultado incierto: consultá el estado antes de repetirlo"}', {status: 503}));
            }
            if (o?.method !== "POST" && path === "state") sequence.push("state");
            return f0(u, o);
          };
          try {
            const button = $$("button", $('[data-riego="ahora"]')).find((b) => b.textContent === label);
            assert(button && !button.disabled, "falta acción válida " + label);
            await clic(button);
            await until(() => $$(".toast").some((t) => t.textContent.includes("resultado incierto")), "aviso de incertidumbre");
            assert(sequence.filter((x) => x === "post").length === 1, "repitió el POST: " + sequence);
            assert(sequence.indexOf("state") > sequence.indexOf("post"), "no consultó estado tras " + route + ": " + sequence);
          } finally { window.fetch = f0; $$(".toast").forEach((t) => t.remove()); }
        }, "riego");
      } finally { STATE_MS = ms0; await abrir("estado"); }
    });
  }

  await test("riego: cada zona regando va en su cuadradito («1 2»), en Riego y en Estado; una salida que no hace lo pedido pone el triángulo", async () => {
    const riegoDevices = {devices: [{id: "riego1", links: [
      {entity: "switch/Bomba", key: "riego1/bomba", role: "bomba"},
      {entity: "switch/Zona 1", key: "riego1/zona1", role: "zona1"},
      {entity: "switch/Zona 2", key: "riego1/zona2", role: "zona2"}
    ]}]};
    const sal = (key, on, observed = on) => ({key, on, observed, owner: on ? "riego" : "", manual: false, manual_remaining_s: null});
    const numeros = (raiz) => $$(".zonas-regando .zona-num", raiz).map((x) => x.textContent).join(" ");
    const marcas = (raiz) => $$(".marca-problema:not([hidden])", raiz);
    await conEstado((fx) => {
      fx.irrigation = {...fx.irrigation, running: true, zone: 1, stage: "pumping", remaining_s: 120, minutes: 5, queue: []};
      fx.outputs = [sal("riego1/bomba", true), sal("riego1/zona1", true), sal("riego1/zona2", true)];
    }, async () => {
      const card = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
      assert(numeros(card) === "1 2", "dos válvulas abiertas: " + numeros(card));
      assert(!marcas(card).length, "triángulo sin problema");
    }, "riego", {devices: riegoDevices});
    await conEstado((fx) => {
      fx.irrigation = {...fx.irrigation, running: false, queue: []};
      fx.outputs = [sal("riego1/bomba", false), sal("riego1/zona1", false, true), sal("riego1/zona2", false)];
    }, async () => {
      const card = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
      assert(!$(".zonas-regando", card), "cuadraditos con todo cerrado");
      assert(marcas(card).length === 2 && marcas(card).every((m) => m.getAttribute("aria-label") === "Una salida de riego no hace lo pedido"), "triángulos: " + marcas(card).length);
      assert(marcas(card)[0].closest("summary")?.parentElement === card, "el triángulo no está en el resumen de la tarjeta plegada");
    }, "riego", {devices: riegoDevices});
    await conEstado((fx) => {
      fx.irrigation = {...fx.irrigation, running: true, zone: 2, stage: "pumping", remaining_s: 60, minutes: 1, queue: []};
      fx.outputs = [sal("riego1/bomba", true), sal("riego1/zona1", false), sal("riego1/zona2", true)];
    }, async () => {
      const card = await until(() => $('[data-portada="riego"]'), "Riego en Estado");
      assert(numeros(card) === "2", "Estado: " + numeros(card));
      assert(!marcas(card).length, "Estado: triángulo sin problema");
    }, "estado", {devices: riegoDevices});
    await conEstado((fx) => {
      fx.irrigation = {...fx.irrigation, running: false, queue: []};
      fx.outputs = [sal("riego1/bomba", false), sal("riego1/zona1", false), sal("riego1/zona2", false)];
      fx.devices = {...(fx.devices || {}), silent: ["riego1"]};
    }, async () => {
      const card = await until(() => $('[data-portada="riego"]'), "Riego en Estado");
      assert(marcas(card).length === 1 && marcas(card)[0].getAttribute("aria-label") === "Equipo de riego sin respuesta", "equipo de riego sin señal: " + marcas(card).length);
    }, "estado", {devices: riegoDevices});
  });

  await test("riego: ningún botón queda pegado al campo de arriba (presostato, caudal y chequeo de flujo, pruebas)", async () => {
    await abrir("riego-config/instalacion");
    await until(() => $(".presostato .action"), "el bloque del presostato");
    const avanzado = $('[data-riego="avanzado"]');
    if (avanzado) avanzado.open = true;
    await sleep(60);
    const acciones = $$("#app .action").filter((a) => visible(a) && !a.parentElement.matches(".grid2, .grid3") && a.previousElementSibling);
    assert(acciones.length >= 2, "pocas acciones para medir: " + acciones.length);
    for (const a of acciones) {
      const luz = a.getBoundingClientRect().top - a.previousElementSibling.getBoundingClientRect().bottom;
      assert(luz >= 8, "«" + a.textContent.trim() + "» queda a " + luz + " px de lo de arriba");
    }
    if (avanzado) avanzado.open = false;
  });

  await test("riego: sin programa, el chip dice «Manual» con una zona abierta a mano, «Prueba» en una prueba y «Detenido» con todo cerrado", async () => {
    const riegoDevices = {devices: [{id: "riego1", links: [
      {entity: "switch/Bomba", key: "riego1/bomba", role: "bomba"},
      {entity: "switch/Zona 1", key: "riego1/zona1", role: "zona1"},
      {entity: "switch/Zona 2", key: "riego1/zona2", role: "zona2"}
    ]}]};
    const sal = (key, on, owner = "") => ({key, on, observed: on, owner, manual: owner === "manual", manual_remaining_s: null});
    const cerradas = () => [sal("riego1/bomba", false), sal("riego1/zona1", false), sal("riego1/zona2", false)];
    const casos = [
      ["zona 1 a mano", (fx) => { fx.irrigation = {...fx.irrigation, running: false, test: null, queue: []}; fx.outputs = [sal("riego1/bomba", false), sal("riego1/zona1", true, "manual"), sal("riego1/zona2", false)]; }, "Manual"],
      ["prueba de la zona 2", (fx) => { fx.irrigation = {...fx.irrigation, running: false, test: {kind: "zone", zone: 2}, queue: []}; fx.outputs = cerradas(); }, "Prueba"],
      ["todo cerrado", (fx) => { fx.irrigation = {...fx.irrigation, running: false, test: null, queue: []}; fx.outputs = cerradas(); }, "Detenido"]];
    for (const [nombre, preparar, esperado] of casos) for (const pantalla of ["estado", "riego"]) await conEstado(preparar, async () => {
      const card = await until(() => pantalla === "estado" ? $('[data-portada="riego"]') : $('[data-riego="ahora"]'), "Riego en " + pantalla);
      const chip = $(":is(.card-head, summary) .chip", card);
      assert(chip && chip.textContent === esperado, pantalla + ", " + nombre + ": el chip dice " + (chip && chip.textContent));
      assert(chip.classList.contains("live") === (esperado !== "Detenido"), pantalla + ", " + nombre + ": el chip no resalta lo que está pasando");
    }, pantalla, {devices: riegoDevices});
  });

  await test("irrigation UI: Pausar y Reanudar conservan el control; las válvulas del riego no ofrecen manual", async () => {
    const riegoDevices = {devices: [{id: "riego1", links: [
      {entity: "switch/Bomba", key: "riego1/bomba", role: "bomba"},
      {entity: "switch/Zona 1", key: "riego1/zona1", role: "zona1"},
      {entity: "switch/Zona 2", key: "riego1/zona2", role: "zona2"}
    ]}]};
    await conEstado((fx) => {
      fx.irrigation = {...fx.irrigation, running: true, zone: 1, stage: "pumping", remaining_s: 120, minutes: 5, queue: []};
      fx.outputs = [
        {key: "riego1/bomba", on: true, owner: "riego", manual: false, observed: true, manual_remaining_s: null},
        {key: "riego1/zona1", on: true, owner: "riego", manual: false, observed: true, manual_remaining_s: null},
        {key: "riego1/zona2", on: false, owner: "", manual: false, observed: false, manual_remaining_s: null}
      ];
    }, () => conOrdenes(async (llamadas) => {
      const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
      for (const key of ["riego1/bomba", "riego1/zona1"]) {
        const fila = salida(key);
        assert(fila, "falta la salida " + key);
        assert(!$("button,input,select,textarea,div.manual", $("details.salida", fila)) && $("summary [data-salida-estado]", fila), "ofrece manual durante la secuencia para " + key);
      }
      const zona2 = salida("riego1/zona2");
      assert(zona2, "falta la otra válvula del mismo riego");
      assert(!$("button,input,select,textarea,div.manual", $("details.salida", zona2)) && $("summary [data-salida-estado]", zona2), "ofrece manual para otra válvula del mismo riego");
      await escribir(campo(ahora, "Cantidad"), 0);
      const pausa = $$("button", ahora).find((b) => b.textContent === "Pausar");
      assert(pausa && !pausa.disabled, "un campo de cantidad inválido bloqueó Pausar");
      assert(!$$("button", ahora).some((b) => b.textContent === "Agregar a cola"), "la tarjeta ofrece Agregar a cola");
      await clic(pausa);
      assert(llamadas[0].path === "irrigate/pause", "Pausar mandó " + JSON.stringify(llamadas));
    }, "riego"), "riego", {devices: riegoDevices});
    await conEstado((fx) => {
      fx.irrigation = {...fx.irrigation, running: true, zone: 1, stage: "paused", remaining_s: 120, pausa_s: 120, minutes: 5, queue: [{zone: 2, minutes: 2}]};
      fx.outputs = [
        {key: "riego1/bomba", on: false, owner: "riego", manual: false, observed: false, manual_remaining_s: null},
        {key: "riego1/zona1", on: false, owner: "riego", manual: false, observed: false, manual_remaining_s: null},
        {key: "riego1/zona2", on: false, owner: "", manual: false, observed: false, manual_remaining_s: null}
      ];
    }, () => conOrdenes(async (llamadas) => {
      const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
      assert(ahora.innerText.includes("Riego pausado") && ahora.innerText.includes("tiempo está detenido"), "no explica el tiempo congelado");
      assert(ahora.innerText.includes("desde hace"), "no muestra desde cuándo está en pausa");
      await escribir(campo(ahora, "Cantidad"), 0);
      const reanudar = $$("button", ahora).find((b) => b.textContent === "Reanudar");
      assert(reanudar && !reanudar.disabled, "un campo de cantidad inválido bloqueó Reanudar");
      assert(ahora.innerText.includes("zona 2"), "perdió la cola");
      await clic(reanudar);
      assert(llamadas[0].path === "irrigate/resume", "Reanudar mandó " + JSON.stringify(llamadas));
    }, "riego"), "riego", {devices: riegoDevices});
  });

  await test("riego: un pedido que queda en cola (202, queued:true) lo dice en el aviso", () => conRiegoOrdenes(async () => {
    const f0 = window.fetch;
    window.fetch = (u, o) => o?.method === "POST" && String(u).endsWith("/cp/api/irrigate")
      ? Promise.resolve(new Response('{"ok":true,"queued":true}', {status: 202})) : f0(u, o);
    try {
      const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
      await escribir(campo(ahora, "Zona"), 1);
      await escribir(campo(ahora, "Cantidad"), 3);
      await clic($$("button", ahora).find((b) => b.textContent === "Regar 3 min"));
      await until(() => $$(".toast").some((t) => t.textContent.includes("Riego de 3 min en cola")), "el aviso que dice en cola: " + $$(".toast").map((t) => t.textContent).join(" | "));
    } finally { window.fetch = f0; }
  }));

  await test("pulido: Agregar fase espera si hay cambios sin guardar en las fases", async () => {
    const antes = await get("phases");
    try {
      await post("phases", {advanced: true});
      await abrir("fases");
      const horas = campo($("#app details.fase[open]"), "Horas de luz"), original = horas.value;
      const agregar = () => $$("#app [data-nueva-fase] button").find((b) => b.textContent === "Agregar fase");
      await escribir(horas, original === "17" ? "18" : "17");
      assert(agregar().disabled, "Agregar fase quedó habilitado con cambios sin guardar: guardaría las otras fases sin Guardar");
      await escribir(horas, original);
      assert(!agregar().disabled, "Agregar fase no volvió a habilitarse al deshacer el cambio");
    } finally { await post("phases", antes); }
  });

  await test("pulido final: Agregar en Control y Reglas despliega el editor sin duplicarlo ni guardar", () => conDiseno(async (fx) => {
    for (const [pantalla, rotulo] of [["controladores", "Agregar ambiente"], ["reglas", "Agregar regla"]]) {
      await abrir(pantalla, true);
      const summary = altaParaTest(rotulo), alta = summary?.parentElement;
      assert(alta && !alta.open && $(".flecha", summary) && !$(":scope > .card", alta), pantalla + ": no entra plegada con flecha");
      await clic(summary);
      const editor = $(":scope > .card", alta);
      assert(editor && visible(editor) && $("details.editor", editor).open && !$(".barra-guardar").hidden, pantalla + ": no desplegó un borrador editable");
      await clic(summary); assert(!alta.open && !visible(editor), pantalla + ": no pliega el editor");
      await clic(summary); assert($(":scope > .card", alta) === editor && $$(".card", alta).length === 1, pantalla + ": duplicó el borrador");
      assert(!fx.llamadas.length, pantalla + ": abrir o cerrar mandó un POST");
    }
  }));

  await test("diseño C: bomba y zona de riego no ofrecen botones: dicen el motivo y llevan a Riego, en Equipos y Control", () => conDiseno(async (fx) => {
    for (const running of [false, true]) for (const pantalla of ["dispositivos", "controladores"]) {
      fx.data.state.irrigation.running = running;
      await abrir(pantalla);
      for (const key of ["clima1/agua", "clima1/zona"]) {
        const row = pantalla === "dispositivos" ? salidaDeEquipo(key) : $$(".manual-activa").find((x) => x.dataset.key === key);
        assert(!$$(".selector-salida button", row).length, pantalla + ": riego ofrece botones de modo");
        assert(/La secuencia de riego maneja/.test(row.textContent) && $('a[href="#riego"]', row), pantalla + ": sin motivo ni camino a Riego");
        assert(!$$("button", row).some((b) => b.textContent === "Extender 15\u00a0min"), "riego permite extender manual");
      }
    }
    assert(fx.llamadas.length === 0, "un selector de riego mandó una orden");
  }));

  const tarjetasRiego = () => $$("#app [data-riego]").filter((e) => !e.parentElement.closest("[data-riego]"));

  const filaZona = (n) => $(`[data-riego="zonas"] [data-zona="${n}"]`);

  const tieneAvisoZona = (el) => el.matches(".notice") || !!el.querySelector(".notice");

  await test("riego pantalla: el menú tiene Riego en Operar", async () => {
    let grupo = null, hayLink = false, enOperar = false;
    for (const el of $$("#nav *")) {
      if (el.classList.contains("nav-grupo")) grupo = el.textContent.trim();
      else if (el.tagName === "A" && el.getAttribute("href") === "#riego") { hayLink = true; enOperar = grupo === "Operar"; }
    }
    assert(hayLink, "el menú no tiene el link a Riego");
    assert(enOperar, "el link Riego no está bajo el grupo Operar (grupo anterior: " + grupo + ")");
  });

  await test("riego pantalla: Riego manual queda primero en reposo y con riego en curso", () => conRiego(async (fx) => {
    fx.data.state.irrigation = {running: false, today: [], next: []};
    await abrir("riego", true);
    const ids = () => tarjetasRiego().map((e) => e.dataset.riego).join(",");
    assert(ids() === "ahora,regue,hoy", "tarjetas en reposo: " + ids());
    fx.data.state.irrigation.running = true;
    await abrir("riego", true);
    assert(ids() === "ahora,regue,hoy", "tarjetas con riego en curso: " + ids());
  }));

  await test("riego config: Programas e Instalación tienen sus propias tarjetas", () => conRiego(async () => {
    await abrir("riego-config", true);
    const ids = () => tarjetasRiego().filter(visible).map((e) => e.dataset.riego).join(",");
    assert(ids() === "programa,zonas", "tarjetas en Programas: " + ids());
    await clic($('.riego-pestanas a[href="#riego-config/instalacion"]'));
    await until(() => ids() === "ajustes,probar", "las tarjetas de Instalación");
    assert($('.riego-pestanas a[aria-current="page"]').textContent === "Instalación", "pestaña activa incorrecta");
  }));

  await test("riego pantalla: Hoy muestra el próximo riego de la zona 1", () => conRiego(async (fx) => {
    fx.data.state.irrigation = {...fx.data.state.irrigation, running: false,
      today: [{zone: 1, at: "07:00", s: 60, ml: null, origin: "manual", completed: true}],
      next: [{zone: 1, at: "19:00", s: 120, ml: null}]};
    await abrir("riego", true);
    const fila = await until(() => $('[data-riego="hoy"] [data-hoy-zona="1"]'), "la fila de hoy de la zona 1");
    const proximo = $(".riego-hoy-proximo", fila);
    assert(proximo?.textContent.includes("19:00") && proximo.nextElementSibling?.textContent.includes("1 riego hoy"),
      "Hoy no prioriza el próximo riego de la zona: " + fila.textContent);
  }));

  await test("riego pantalla: la tarjeta Riego detenida muestra el próximo riego en el resumen", () => conRiego(async (fx) => {
    fx.data.state.irrigation = {...fx.data.state.irrigation, running: false, today: [],
      next: [{zone: 2, at: "19:30", s: 90, ml: null}]};
    await abrir("riego", true);
    const tarjeta = await until(() => $('[data-riego="ahora"]'), "la tarjeta Riego de ahora");
    const resumen = tarjeta.querySelector("summary");
    assert(resumen && resumen.textContent.includes("Próximo riego: zona 2 a las 19:30"), "el resumen de Riego detenido no muestra el próximo riego: " + (resumen ? resumen.textContent : "sin summary"));
  }));

  // Sin achique: Probar salidas no tiene «Desagotar», aunque un nodo con firmware viejo informe ese botón.
  await test("riego pantalla: Probar salidas no tiene Desagotar aunque el equipo informe el botón", () => conRiego(async (fx) => {
    fx.data.devices.devices[0].settings.push({kind: "button", name: "Desagotar", entity: "button/Desagotar", value: null, min: null, max: null, step: null, unit: null, config: true});
    await abrir("riego-config/instalacion", true);
    const probar = await until(() => $('[data-riego="probar"]'), "la tarjeta Probar salidas");
    assert(!$$("button", probar).some((b) => /desagotar/i.test(b.textContent)), "Probar salidas tiene un botón Desagotar");
  }));

  await test("riego pantalla: zona con Zona max abierta en 0 muestra .notice", () => conRiego(async (fx) => {
    fx.data.devices.devices[0].settings = [zonaMax(0)];
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    assert(tieneAvisoZona(fila), "la zona 1 con Zona max abierta en 0 no muestra .notice");
  }));

  await test("riego pantalla: programa de 20 s bajo Zona max abierta de 30 no muestra aviso", () => conRiego(async (fx) => {
    fx.data["irrigation/programs"] = {zones: [{zone: 1, enabled: true, unit: "s", flow_ml_min: 0, prime_s: 0, blocks: [{count: 4, amount: 20, start_min: 120, every_min: 120}]}]};
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    assert(!tieneAvisoZona(fila), "la zona 1 con 20 s y Zona max abierta en 30 muestra .notice");
  }));

  await test("riego pantalla: cebado que pasa la Zona max abierta muestra .notice al tipear", () => conRiego(async (fx) => {
    fx.data["irrigation/programs"] = {zones: [{zone: 1, enabled: true, unit: "s", flow_ml_min: 0, prime_s: 0, blocks: [{count: 4, amount: 20, start_min: 120, every_min: 120}]}]};
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    await escribir(campo(fila, "Cebado (s)"), 15);
    assert(tieneAvisoZona(fila), "20 s de riego + 15 s de cebado superan 30 s y no hay .notice");
    await escribir(campo(fila, "Cebado (s)"), 5);
    assert(!tieneAvisoZona(fila), "20 s de riego + 5 s de cebado no superan 30 s y hay .notice");
  }));

  await test("riego pantalla: Guardar de la zona manda irrigation/programs con prime_s", () => conRiego(async (fx) => {
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path === "irrigation/programs") pidio.push(body); return null; };
    fx.data["irrigation/programs"] = {zones: [{zone: 1, enabled: true, unit: "s", flow_ml_min: 0, prime_s: 0, blocks: [{count: 4, amount: 20, start_min: 120, every_min: 120}]}]};
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    await escribir(campo(fila, "Cebado (s)"), 5);
    await clic(boton(fila, "Guardar"));
    await until(() => pidio.length > 0, "el POST irrigation/programs");
    const z1 = (pidio[0].zones || []).find((z) => z.zone === 1);
    assert(z1 && z1.prime_s === 5 && z1.blocks[0].amount === 20, "el POST no lleva prime_s 5 en la zona 1: " + JSON.stringify(pidio[0]));
  }));

  await test("riego pantalla: ml sin caudal deshabilita la opción ml con su motivo", () => conRiego(async () => {
    await abrir("riego", true);
    const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
    const ml = $('option[value="ml"]', ahora);
    assert(ml && ml.disabled, "la opción ml no está deshabilitada sin caudal");
    assert(ahora.textContent.includes("ml se habilita cuando la zona tenga caudal"), "falta el motivo de ml deshabilitado");
  }));

  await test("riego pantalla: Regar desde la pantalla hace POST irrigate con zona y segundos (3 min = 180 s)", () => conRiego(async (fx) => {
    fx.data.devices.devices[0].settings = [zonaMax(600)]; // 3 min tiene que entrar en el máximo de la válvula
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path === "irrigate") pidio.push(body); return null; };
    await abrir("riego", true);
    const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
    await escribir(campo(ahora, "Zona"), 2);
    await escribir(campo(ahora, "Cantidad"), 3);
    await clic(boton(ahora, "Regar 3 min"));
    await until(() => pidio.length > 0, "el POST irrigate");
    assert(String(pidio[0].zone) === "2" && Number(pidio[0].seconds) === 180 && !("minutes" in pidio[0]),
      "el POST irrigate no es {zone: 2, seconds: 180}: " + JSON.stringify(pidio[0]));
  }));

  await test("riego pantalla: con caudal, Regar en ml hace POST irrigate con ml y sin seconds", () => conRiego(async (fx) => {
    fx.data.devices.devices[0].settings = [zonaMax(600)]; // 100 ml a 50 ml/min = 120 s, dentro del máximo
    fx.data["irrigation/programs"] = {zones: [{zone: 1, enabled: true, unit: "ml", flow_ml_min: 50, prime_s: 0, blocks: [{count: 4, amount: 100, start_min: 120, every_min: 120}]}]};
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path === "irrigate") pidio.push(body); return null; };
    await abrir("riego", true);
    const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
    await escribir(campo(ahora, "Zona"), 1);
    const unidad = $$("select", ahora).find((s) => s.querySelector('option[value="ml"]'));
    assert(unidad, "no está el selector de unidad");
    await escribir(unidad, "ml");
    unidad.dispatchEvent(new Event("change", {bubbles: true}));
    await escribir(campo(ahora, "Cantidad"), 100);
    await clic(boton(ahora, "Regar 100 ml"));
    await until(() => pidio.length > 0, "el POST irrigate");
    assert(String(pidio[0].zone) === "1" && Number(pidio[0].ml) === 100 && !("seconds" in pidio[0]) && !("minutes" in pidio[0]),
      "el POST irrigate no es {zone, ml}: " + JSON.stringify(pidio[0]));
  }));

  await test("riego pantalla: guardar Zona max abierta desde ajustes hace POST devices/setting", () => conRiego(async (fx) => {
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path === "devices/setting") {
      pidio.push(body);
      fx.data.devices.devices[0].settings = [zonaMax(body.value)];
    } return null; };
    await abrir("riego-config/instalacion", true);
    const ajustes = await until(() => $('[data-riego="ajustes"]'), "la tarjeta ajustes");
    const input = await until(() => campo(ajustes, "Zona max abierta"), "el campo Zona max abierta");
    await escribir(input, 45);
    await clic(boton(input.closest(".sub"), "Guardar"));
    await until(() => pidio.length > 0, "el POST devices/setting");
    assert(pidio[0].device === "riego" && pidio[0].entity === "zona_max_abierta" && Number(pidio[0].value) === 45,
      "POST devices/setting inesperado: " + JSON.stringify(pidio[0]));
    await until(() => boton(input.closest(".sub"), "Guardado"), "confirmación del máximo");
  }));

  await test("riego portada: la tarjeta Riego es chica, sin controles, con Ver riego", () => conRiego(async () => {
    await abrir("estado", true);
    const link = await until(() => $$('#app a[href="#riego"]').find((a) => /Ver riego/.test(a.textContent)), "el link Ver riego en la portada");
    const card = link.closest(".card");
    assert(card?.querySelector("h2")?.textContent === "Riego", "el link Ver riego no está en la tarjeta Riego");
    assert(!card.querySelector("input, select, button"), "la tarjeta Riego de la portada tiene controles");
  }));

  // Programa de riego por zona. El cotidiano (cantidad, horario, activación, resumen) va antes que
  // Calibración (caudal) e Instalación y pruebas (cebado). Luz de la fase vege: 06:00 a 24:00. start_min cuenta desde que prende la luz: 120 -> 08:00.
  const zonaPrograma = (zone, over = {}) => ({zone, enabled: false, unit: "s", flow_ml_min: 0, prime_s: 0,
    blocks: [{count: 4, amount: 120, start_min: 120, every_min: 120}], ...over});

  const conPrograma = (zonas, fn) => conRiego(async (fx) => {
    fx.leer = async (path) => (path === "irrigation/programs" ? fx.json({zones: zonas}) : null);
    fx.data.state.irrigation = {today: [], next: []};
    // La preparación por zona viene de GET /irrigation/zones; sin zonas, como el estado de arriba.
    fx.data["irrigation/zones"] = {pressure_switch: false, pump: null, zones: []};
    return fn(fx);
  });

  // Antes fijaba cebado, luego caudal, luego programa. Esos tres rótulos siguen, en el orden nuevo.
  await test("riego programa: en cada zona el orden es programa, calibración e instalación", () => conPrograma([zonaPrograma(1, {flow_ml_min: 40})], async () => {
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    const partes = $$("[data-parte]", fila).map((e) => e.getAttribute("data-parte"));
    assert(partes.join(",") === "programa,calibracion,instalacion", "orden de partes: " + partes.join(","));
    const txt = fila.textContent;
    const pos = ["Programa", "Calibración", "Caudal", "Instalación", "Cebado"].map((r) => txt.indexOf(r));
    assert(pos.every((p) => p >= 0), "faltan rotulos en la zona 1: " + JSON.stringify(pos));
    assert(pos.every((p, i) => i === 0 || p > pos[i - 1]), "orden distinto de programa, calibración, caudal, instalación, cebado: " + JSON.stringify(pos));
  }));

  // El programa de todos los días (cantidad, horario, activación, resumen) va antes que calibrar el caudal
  // y que la instalación o las pruebas. Con el orden viejo no hay data-parte: falla este assert.
  await test("riego programa: cantidad, horario, activación y resumen van antes que calibración e instalación", () => conPrograma([
    zonaPrograma(1, {enabled: true, flow_ml_min: 40, blocks: [
      {count: 4, amount: 120, start_min: 120, every_min: 120},
      {count: 2, amount: 60, start_min: 600, every_min: 180}]})], async () => {
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    const partes = $$("[data-parte]", fila).map((e) => e.getAttribute("data-parte"));
    assert(partes.join(",") === "programa,calibracion,instalacion",
      "el programa cotidiano no está separado de calibración e instalación: " + (partes.join(",") || "(sin partes)"));
    const programa = $('[data-parte="programa"]', fila);
    const calibracion = $('[data-parte="calibracion"]', fila);
    const instalacion = $('[data-parte="instalacion"]', fila);
    const orden = ["Cantidad", "Horario", "Activación", "Resumen"].map((s) => programa.textContent.indexOf(s));
    assert(orden.every((p, i) => p >= 0 && (i === 0 || p > orden[i - 1])), "cantidad, horario, activación y resumen no van en ese orden: " + orden.join(","));
    const resumen = $("[data-resumen=programa]", programa);
    assert(resumen && programa.textContent.indexOf("Activación") < programa.textContent.indexOf(resumen.textContent), "el resumen no queda después de la activación");
    assert(/estimaci[oó]n/i.test(resumen.textContent), "el cálculo del horario en el navegador no está rotulado como estimación: " + resumen.textContent);
    assert($$("[data-bloque]", programa).length === 2, "no muestra el bloque adicional guardado");
    assert(boton(programa, "Copiar programa de…"), "falta Copiar programa en el programa");
    assert(campo(calibracion, "Caudal (ml/min por gotero)") && !campo(calibracion, "Cebado (s)"), "calibración no quedó sólo con el caudal");
    assert(campo(instalacion, "Cebado (s)") && !$$("[data-bloque]", instalacion).length, "instalación mezcló bloques del programa");
    assert(!campo(programa, "Cebado (s)"), "el cebado sigue en el programa cotidiano");
  }));

  // Una zona instalada y siete programas inactivos: la lista de zonas de Riego (programas) muestra sólo la 1.
  await test("riego zonas: una zona instalada y siete programas inactivos muestran sólo la zona 1", () => conPrograma([1, 2, 3, 4, 5, 6, 7, 8].map((n) => zonaPrograma(n)), async (fx) => {
    const d = fx.data.devices.devices[0];
    d.links = d.links.filter((l) => !/^zona[2-8]$/.test(l.role || ""));
    await abrir("riego-config", true);
    const zonas = await until(() => {
      const v = [...new Set($$('[data-riego="zonas"] [data-zona]').map((e) => e.dataset.zona))];
      return v.length ? v : null;
    }, "las zonas de Riego (programas)");
    assert(zonas.join(",") === "1", "zonas mostradas: " + zonas.join(","));
  }));

  // Un programa activo de una zona sin salida no se pierde: va a «Pendientes de asignar» y su tarjeta lleva el aviso.
  await test("riego zonas: un programa activo sin salida va a Pendientes de asignar y se marca", () => conPrograma([zonaPrograma(1), zonaPrograma(5, {enabled: true, flow_ml_min: 40})], async (fx) => {
    const d = fx.data.devices.devices[0];
    d.links = d.links.filter((l) => l.role !== "zona5");
    await abrir("riego-config", true);
    const pendientes = await until(() => $('[data-riego="zonas"] [data-zonas="sin-salida"]'), "la sección Pendientes de asignar");
    assert(pendientes.querySelector("h3")?.textContent === "Pendientes de asignar", "título de la sección: " + pendientes.querySelector("h3")?.textContent);
    const fila = $('[data-zona="5"]', pendientes);
    assert(fila && tieneAvisoZona(fila), "la zona 5 sin salida no lleva aviso");
  }));

  // Zona max abierta en 0: el aviso de la zona enlaza al campo del ajuste (un solo campo de máximo en la pantalla).
  await test("riego zonas: Zona max abierta en 0 avisa y el enlace abre el campo", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40})], async (fx) => {
    fx.data.devices.devices[0].settings = [zonaMax(0)];
    await abrir("riego-config", true);
    const enlace = await until(() => $$('[data-riego="zonas"] [data-aviso-max] a.btn').find((a) => (a.getAttribute("href") || "").startsWith("#riego-config")), "el enlace del aviso de máximo");
    assert(enlace.getAttribute("href").includes("campo=zona-max"), "el enlace no pide el campo: " + enlace.getAttribute("href"));
    assert($$('#app [data-campo="zona_max_abierta"]').length === 1, "el máximo aparece más de una vez en la pantalla");
  }));

  await test("riego programa: guardar una zona conserva bloques, unidad y las zonas sin salida", () => conPrograma([
    zonaPrograma(1, {enabled: true, unit: "s", flow_ml_min: 40, prime_s: 10, blocks: [
      {count: 4, amount: 120, start_min: 120, every_min: 120},
      {count: 2, amount: 80, start_min: 700, every_min: 90}]}),
    zonaPrograma(2, {enabled: true, unit: "ml", flow_ml_min: 25, prime_s: 7, blocks: [
      {count: 3, amount: 200, start_min: 60, every_min: 180},
      {count: 1, amount: 50, start_min: 900, every_min: 60}]}),
    zonaPrograma(4, {enabled: false, unit: "s", flow_ml_min: 12, prime_s: 3, blocks: [
      {count: 2, amount: 30, start_min: 15, every_min: 45},
      {count: 5, amount: 15, start_min: 400, every_min: 30}]})], async (fx) => {
    fx.data.devices.devices[0].links = fx.data.devices.devices[0].links.filter((l) => l.role !== "zona2");
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path === "irrigation/programs") pidio.push(body); return null; };
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    assert($$("[data-bloque]", fila).length === 2, "la zona 1 no muestra sus dos bloques");
    const fila2 = filaZona(2);
    assert(fila2 && $$("[data-bloque]", fila2).length === 2, "la zona 2 sin salida no muestra sus dos bloques");
    assert(!filaZona(4), "la zona 4 apagada y sin salida no se muestra, pero tiene que viajar en el POST");
    await escribir(campo($$("[data-bloque]", fila)[0], "Cantidad (s o ml por riego)"), "90");
    await clic(boton(fila, "Guardar"));
    await until(() => pidio.length > 0, "el POST irrigation/programs");
    const por = (n) => (pidio[0].zones || []).find((z) => Number(z.zone) === n);
    const ids = (pidio[0].zones || []).map((z) => Number(z.zone)).sort((a, b) => a - b);
    assert(ids.join(",") === "1,2,4", "el POST no manda la lista completa: " + ids.join(","));
    const z1 = por(1);
    assert(z1 && z1.unit === "s" && Number(z1.prime_s) === 10 && Number(z1.flow_ml_min) === 40 && (z1.blocks || []).length === 2 &&
      Number(z1.blocks[0].amount) === 90 && Number(z1.blocks[1].amount) === 80 && Number(z1.blocks[1].count) === 2 && Number(z1.blocks[1].start_min) === 700,
      "guardar la zona 1 no conservó su segundo bloque: " + JSON.stringify(z1));
    const z2 = por(2);
    assert(z2 && z2.enabled === true && z2.unit === "ml" && Number(z2.flow_ml_min) === 25 && Number(z2.prime_s) === 7 && (z2.blocks || []).length === 2 &&
      Number(z2.blocks[0].amount) === 200 && Number(z2.blocks[0].count) === 3 && Number(z2.blocks[1].amount) === 50 && Number(z2.blocks[1].start_min) === 900,
      "guardar la zona 1 alteró la zona 2: " + JSON.stringify(z2));
    const z4 = por(4);
    assert(z4 && z4.enabled === false && z4.unit === "s" && Number(z4.flow_ml_min) === 12 && Number(z4.prime_s) === 3 && (z4.blocks || []).length === 2 &&
      Number(z4.blocks[0].amount) === 30 && Number(z4.blocks[1].count) === 5,
      "la zona 4 sin salida no viajó entera: " + JSON.stringify(z4));
  }));

  await test("riego programa: un horario que cruza medianoche estima primero y último", () => conPrograma([
    zonaPrograma(1, {enabled: true, flow_ml_min: 40, blocks: [{count: 3, amount: 60, start_min: 180, every_min: 120}]})], async (fx) => {
    fx.data.phases.phases.push({name: "noche-larga", lights_on: "20:00", light_minutes: 600, day: {temp: 24, rh: 60}, night: {temp: 20, rh: 60}});
    fx.data.phases.active = "noche-larga";
    fx.data.state.phase = "noche-larga";
    fx.data.state.light = {...(fx.data.state.light || {}), mode: "schedule", state: "on"};
    await abrir("riego-config", true);
    const resumen = await until(() => {
      const r = $("[data-resumen=programa]", filaZona(1));
      return r && /primero 23:00/.test(r.textContent) ? r : null;
    }, "el resumen con primero 23:00");
    assert(/estimaci[oó]n/i.test(resumen.textContent), "el cruce de medianoche no está rotulado como estimación: " + resumen.textContent);
    assert(/último 03:00/.test(resumen.textContent), "falta último 03:00: " + resumen.textContent);
    assert(!/fuera de la luz/i.test(filaZona(1).textContent), "23:00, 01:00 y 03:00 caen en la luz 20:00 a 06:00 y avisó fuera: " + filaZona(1).textContent);
  }));

  await test("riego programa: primero y ultimo respetan el horario entre bloques", () => conPrograma([
    zonaPrograma(1, {enabled: true, flow_ml_min: 40, blocks: [
      {count: 2, amount: 60, start_min: 600, every_min: 60},
      {count: 2, amount: 60, start_min: 120, every_min: 60}
    ]})], async (fx) => {
    fx.data.phases.phases.push({name: "orden-bloques", lights_on: "06:00", light_minutes: 1440, day: {temp: 24, rh: 60}, night: {temp: 20, rh: 60}});
    fx.data.phases.active = "orden-bloques";
    fx.data.state.phase = "orden-bloques";
    await abrir("riego-config", true);
    const resumen = await until(() => {
      const r = $("[data-resumen=programa]", filaZona(1));
      return r && /primero 08:00/.test(r.textContent) ? r : null;
    }, "el resumen con primero 08:00");
    assert(/último 17:00/.test(resumen.textContent), "falta último 17:00: " + resumen.textContent);
  }));

  await test("riego programa: el aviso de fuera de luz es una estimación", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40})], async (fx) => {
    fx.data.phases.active = "sin-luz"; fx.data.state.phase = "sin-luz";
    fx.data.phases.phases.find((p) => p.name === "sin-luz").light_minutes = 180;
    fx.data.state.light = {...(fx.data.state.light || {}), mode: "schedule", state: "on"};
    await abrir("riego-config", true);
    const aviso = await until(() => $$(".notice", filaZona(1)).find((p) => /fuera de la luz/i.test(p.textContent)), "el aviso fuera de luz");
    assert(/estimaci[oó]n/i.test(aviso.textContent), "el aviso JS no dice estimación: " + aviso.textContent);
  }));

  // Bloques propios: apagado y con el bloque de fábrica es una zona sin programa, que arranca en blanco.
  await test("riego programa: un programa apagado no muestra un horario estimado", () => conPrograma([zonaPrograma(1, {enabled: false, flow_ml_min: 40,
    blocks: [{count: 3, amount: 90, start_min: 60, every_min: 120}]})], async () => {
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    assert($(".fila-sub", fila)?.textContent.startsWith("Programa apagado"), "fila: " + $(".fila-sub", fila)?.textContent);
    const resumen = $("[data-resumen=programa]", fila);
    assert(resumen?.textContent === "Programa apagado. Los bloques quedan guardados.", "resumen: " + resumen?.textContent);
  }));

  await test("riego programa: ml sin caudal deja la unidad inutilizable y la comparación es estimación", () => conPrograma([
    zonaPrograma(1, {enabled: false, unit: "ml", flow_ml_min: 0, blocks: [{count: 1, amount: 40, start_min: 120, every_min: 120}]})], async () => {
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    const ml = $$("option", fila).find((o) => o.value === "ml");
    assert(ml && ml.disabled, "ml está habilitado con caudal 0");
    const aviso = $$(".notice", fila).find((p) => /no se puede comparar/.test(p.textContent));
    assert(aviso && /estimaci[oó]n/i.test(aviso.textContent), "la comparación JS no dice estimación: " + (aviso && aviso.textContent));
    const cal = $('[data-parte="calibracion"]', fila);
    assert(cal && campo(cal, "Caudal (ml/min por gotero)"), "el caudal no está en calibración");
  }));

  await test("riego programa: unidad ml deshabilitada sin caudal, con el motivo visible", () => conPrograma([zonaPrograma(1, {flow_ml_min: 0})], async () => {
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    const ml = await until(() => $$("option, label, button", fila).find((e) => e.textContent.trim() === "ml"), "la opcion ml de la zona 1");
    const control = ml.matches("option") ? ml : (ml.querySelector("input, select, option") ?? ml);
    assert(control.disabled === true, "ml esta habilitado con caudal 0");
    assert(/sin caudal/i.test(fila.textContent), "falta el motivo de ml deshabilitado en la zona 1");
  }));

  // Zona max abierta se compara en segundos: con ml, el caudal de la zona pasa los ml a segundos (ml * 60 / ml/min, como el equipo).
  await test("riego programa: con ml, Zona max abierta compara los segundos que da el caudal de la zona", () => conPrograma([zonaPrograma(1, {enabled: true, unit: "ml", flow_ml_min: 40, blocks: [{count: 1, amount: 40, start_min: 120, every_min: 120}]})], async () => {
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    // 40 ml a 40 ml/min son 60 s: pasan la Zona max abierta de 30 s de la fixture.
    assert(/supera «Máximo de la zona»/.test(fila.textContent), "40 ml a 40 ml/min son 60 s y no avisan que pasan la Zona max de 30 s: " + fila.textContent);
    // 10 ml a 40 ml/min son 15 s: no pasan.
    await escribir(campo(fila, "Cantidad (s o ml por riego)"), 10);
    assert(!/supera «Máximo de la zona»/.test(fila.textContent), "10 ml a 40 ml/min son 15 s y avisan que pasan la Zona max de 30 s");
  }));

  await test("riego programa: la fila muestra el resumen y Regar 1 min queda en Calibración", () => conPrograma([zonaPrograma(1, {enabled: true})], async (fx) => {
    fx.data.devices.devices[0].settings = [zonaMax(120)];  // Con 30 s el tope ya recorta «Regar 1 min»
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    const cabecera = $(".fila", fila);
    assert(cabecera && $(".fila-texto h3", cabecera), "la fila de la zona 1 no tiene el nombre en un h3 dentro de .fila-texto");
    assert($(".fila-sub", cabecera)?.textContent === "1 bloque · 4 riegos por día", "el resumen de la fila es: " + $(".fila-sub", cabecera)?.textContent);
    const medir = boton($('[data-parte="calibracion"]', fila), "Regar 1 min");
    assert(!visible(medir), "Regar 1 min quedó en Programas");
    const editor = $("details.editor", fila);
    assert(editor && !editor.open && $("summary", editor)?.textContent.includes("Editar programa"), "el editor del programa no está plegado bajo Editar programa");
  }));

  await test("riego programa: un borrador que cambia el cebado abre Editar programa, y uno igual al guardado no", () => conPrograma([zonaPrograma(1, {enabled: true, prime_s: 5})], async () => {
    try {
      drafts["zona:1:cebado"] = "7";
      await abrir("riego-config", true);
      const editor = $("details.editor", await until(() => filaZona(1), "la fila de la zona 1"));
      assert(editor && editor.open, "con el cebado tipeado en 7 (guardado 5) el editor no quedó abierto");
      drafts["zona:1:cebado"] = "5.0";
      await abrir("riego-config", true);
      const igual = $("details.editor", await until(() => filaZona(1), "la fila de la zona 1 otra vez"));
      assert(igual && !igual.open, "con el cebado tipeado en 5.0 (guardado 5) el editor se abrió igual");
    } finally { delete drafts["zona:1:cebado"]; }
  }));

  await test("riego programa: Agregar bloque y Copiar programa de… son ghost, Quitar bloque danger o ghost sin poder quitar, y el selector de origen dice Zona de origen", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40}), zonaPrograma(2, {enabled: true, flow_ml_min: 25})], async () => {
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    const quitar = () => $$("[data-bloque]", fila).map((b) => boton(b, "Quitar bloque"));
    assert(boton(fila, "Agregar bloque")?.className === "ghost", "Agregar bloque no es ghost: " + JSON.stringify(boton(fila, "Agregar bloque")?.className));
    assert(quitar()[0]?.disabled && quitar()[0].className === "ghost", "con un solo bloque, Quitar bloque no quedó ghost y deshabilitado: " + JSON.stringify(quitar()[0]?.className));
    await clic(boton(fila, "Agregar bloque"));
    assert(quitar().length === 2 && quitar().every((b) => b.className === "danger"), "con dos bloques, Quitar bloque no es danger: " + quitar().map((b) => JSON.stringify(b.className)).join(","));
    assert(boton(fila, "Copiar programa de…")?.className === "ghost", "Copiar programa de… no es ghost: " + JSON.stringify(boton(fila, "Copiar programa de…")?.className));
    assert($$("select", fila).some((s) => s.getAttribute("aria-label") === "Zona de origen"), "ningún selector de la zona 1 tiene aria-label Zona de origen");
    // «Agregar zona» es un enlace a Configurar salidas; conserva su clase.
    assert($('[data-riego="zonas"] [data-agregar-zona]')?.className === "agregar", "Agregar zona no es «agregar»: " + JSON.stringify($('[data-riego="zonas"] [data-agregar-zona]')?.className));
  }));

  await test("riego programa: con ml y sin caudal, Zona max abierta dice que no se puede comparar", () => conPrograma([zonaPrograma(1, {enabled: false, unit: "ml", flow_ml_min: 0, blocks: [{count: 1, amount: 40, start_min: 120, every_min: 120}]})], async () => {
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    assert(/no se puede comparar con «Máximo de la zona»/.test(fila.textContent), "con ml sin caudal no dice que no se puede comparar con la Zona max: " + fila.textContent);
  }));

  await test("riego programa: Regar 1 min manda irrigate con zone y seconds 60, sin minutes", () => conPrograma([zonaPrograma(1, {flow_ml_min: 40})], async (fx) => {
    fx.data.devices.devices[0].settings = [zonaMax(120)];  // Con 30 s el tope ya recorta «Regar 1 min»
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path === "irrigate") pidio.push(body); return null; };
    await abrir("riego-config/instalacion", true);
    const fila = await until(() => $('[data-calibracion] [data-zona="1"]'), "la zona 1 en Instalación");
    const medir = await until(() => boton(fila, "Regar 1 min"), "el botón Regar 1 min de la zona 1");
    assert(visible(medir), "la medición no se puede abrir desde Instalación");
    await clic(medir);
    await until(() => pidio.length > 0, "el POST irrigate");
    const b = pidio[0];
    assert(String(b.zone) === "1" && Number(b.seconds) === 60 && !("minutes" in b), "irrigate inesperado: " + JSON.stringify(b));
  }));

  await test("riego programa: Guardar hace POST irrigation/programs con el JSON del contrato", () => conPrograma([zonaPrograma(1, {flow_ml_min: 40, prime_s: 10})], async (fx) => {
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path === "irrigation/programs") pidio.push(body); return null; };
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    const activo = await until(() => $$("select", fila).find((s) => [...s.options].some((o) => o.value === "si")), "el select Activo de la zona 1");
    activo.value = "si";
    activo.dispatchEvent(new Event("change", {bubbles: true}));
    // Sin programa guardado la zona arranca en blanco: el horario de fábrica se escribe a mano.
    for (const [k, v] of [["amount", 120], ["count", 4], ["start_min", 2], ["every_min", 2]]) await escribir($('[data-campo="block:0:' + k + '"]', fila), v);
    await clic(await until(() => boton(fila, "Guardar"), "el boton Guardar de la zona 1"));
    await until(() => pidio.length > 0, "el POST irrigation/programs");
    const body = pidio[0];
    assert(Object.keys(body).sort().join() === "phase_programs,programs_by_phase,zones", "claves del POST inesperadas: " + Object.keys(body).join());
    assert(body.programs_by_phase === false && JSON.stringify(body.phase_programs) === "{}", "la config general vieja activó o creó programas propios");
    const z = body.zones.find((x) => Number(x.zone) === 1) || {};
    const b = (z.blocks || [])[0] || {};
    assert(z.enabled === true && z.unit === "s" && Number(z.flow_ml_min) === 40 && Number(z.prime_s) === 10 && (z.blocks || []).length === 1 &&
      Number(b.count) === 4 && Number(b.amount) === 120 && Number(b.start_min) === 120 && Number(b.every_min) === 120,
      "el POST no sigue el contrato: " + JSON.stringify(z));
  }));

  await test("riego programa: 4 riegos de 120 s dan resumen, total 480 s y primero y ultimo HH:MM", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40, prime_s: 10})], async () => {
    await abrir("riego-config", true);
    const fila = await until(() => (filaZona(1) && /4 riegos/.test(filaZona(1).textContent) ? filaZona(1) : null), "el resumen de 4 riegos en la zona 1");
    const t = fila.textContent;
    // Entre número y unidad va espacio duro (U+00A0), como en conUnidad: \s lo acepta.
    assert(/4 riegos de 120\ss/.test(t), "falta '4 riegos de 120 s': " + t.slice(Math.max(0, t.indexOf("4 riegos") - 40), t.indexOf("4 riegos") + 120));
    assert(/total 480\ss/.test(t), "falta total 480 s");
    assert(/primero 08:00/.test(t) && /último 14:00/.test(t), "faltan primero 08:00 y ultimo 14:00 (luz desde 06:00)");
  }));

  await test("riego programa: una fase sin luz no muestra horarios de pulsos", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40, prime_s: 10})], async (fx) => {
    fx.data.phases.active = "sin-luz"; fx.data.state.phase = "sin-luz";
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la zona 1 sin luz");
    const resumen = $("[data-resumen=programa]", fila);
    assert(/0 h de luz/.test(resumen?.textContent) && !/primero|último|\d+:\d+/.test(resumen.textContent), "resumen: " + resumen?.textContent);
  }));

  await test("riego programa: la tarjeta hoy muestra today y next en s y ml", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40})], async (fx) => {
    fx.data.state.irrigation = {
      today: [{zone: 1, at: "08:00", s: 120, ml: 80, origin: "programa", completed: true}],
      next: [{zone: 1, at: "10:00", s: 120, ml: 80}]};
    await abrir("riego", true);
    const hoy = await until(() => (($('[data-riego="hoy"]')?.textContent || "").includes("10:00") ? $('[data-riego="hoy"]') : null), "la tarjeta hoy con el proximo riego");
    const t = hoy.textContent;
    assert(/08:00/.test(t) && /120\s*s/.test(t) && /80\s*ml/.test(t), "hoy no muestra today en s y ml: " + t.slice(0, 200));
  }));

  await test("riego programa: la portada tiene Riego sin controles y con el link Ver riego", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40})], async () => {
    await abrir("estado", true);
    const card = await until(() => tarjeta("Riego"), "la tarjeta Riego en la portada");
    const link = await until(() => $$("a", card).find((a) => a.textContent.trim() === "Ver riego"), "el link Ver riego en la tarjeta Riego");
    assert(link.getAttribute("href") === "#riego", "Ver riego no apunta a #riego");
    assert($$("button, input, select", card).length === 0, "la tarjeta Riego de la portada tiene controles");
  }));

  await test("riego programa: el editor de reglas no ofrece la accion regar", () => conDiseno(async () => {
    await abrir("reglas");
    await until(() => $$("#app option").find((o) => o.textContent.trim() === "Prender/apagar"), "las opciones de accion de reglas");
    assert(!$$("#app option").some((o) => o.textContent.trim().toLowerCase() === "regar"), "el editor de reglas todavia ofrece regar");
  }));

  // Presostato y pruebas de riego: select en Ajustes, tarjeta probar, salidas de riego fuera de reglas.
  // Escritos antes que la UI: fallan en rojo hasta implementarla.
  const conPruebasRiego = (fn, irr = {}) => conRiego(async (fx) => {
    for (const k of Object.keys(drafts)) if (k.startsWith("probar:") || k === "riego:presostato" || k.startsWith("riego:avanzado:")) delete drafts[k];
    fx.data.state.irrigation = {today: [], next: [], pressure_switch: false, test: null, running: null,
      outputs: ["riego/bomba", "riego/zona1", "riego/zona2"], ...irr};
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path.startsWith("irrigation/")) pidio.push({path, body}); return null; };
    return fn(fx, pidio);
  });

  const probarCard = () => $('[data-riego="probar"]');

  const botonDe = (raiz, texto) => $$("button", raiz).find((b) => b.textContent.trim() === texto);

  const guardarDe = (el) => { for (let p = el.parentElement; p; p = p.parentElement) { const b = botonDe(p, "Guardar"); if (b) return b; } return null; };

  const sinControles = (el) => { const c = el.cloneNode(true); $$("button, input, select", c).forEach((x) => x.remove()); return c.textContent; };

  const AVISO_BOMBA = "Sin válvula abierta la bomba empuja contra cerrado: unos segundos y nada más.";

  await test("riego zonas: zona sin salida con programa muestra su aviso y deshabilita Regar 1 min y Probar", () => conPrograma([zonaPrograma(1), zonaPrograma(2, {enabled: true, flow_ml_min: 40})], async (fx) => {
    fx.data.devices.devices[0].settings = [zonaMax(120)];  // Con 30 s el tope ya recorta «Regar 1 min»
    fx.data.devices.devices[0].links = fx.data.devices.devices[0].links.filter((l) => l.role !== "zona2");
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(2), "la fila de la zona 2 sin salida");
    assert(fila.textContent.includes("Falta asignar Zona 2: el programa se guarda pero no riega. Asignar en Equipos"), "falta el aviso de zona sin salida: " + fila.textContent.slice(0, 160));
    const regar = $$("button", fila).find((b) => b.textContent === "Regar 1 min");
    assert(regar && regar.disabled, "Regar 1 min de la zona sin salida no está deshabilitado");
    const probar = $$("button", $('[data-riego="probar"]')).find((b) => b.textContent === "Abrir zona 2 sin bomba");
    assert(probar && probar.disabled, "Probar de la zona sin salida no está deshabilitado");
    const regar1 = $$("button", filaZona(1)).find((b) => b.textContent === "Regar 1 min");
    assert(regar1 && !regar1.disabled, "Regar 1 min de la zona 1 con salida quedó deshabilitado");
  }));

  // Riego puntual: la zona ya no es un número libre. Se elige entre las que tienen la válvula instalada.
  const regarAhora = (raiz) => $("button.regar-ya", raiz);
  const limpiarPuntual = () => { for (const k of ["riego:zona", "riego:cant", "riego:unidad"]) delete drafts[k]; };
  const selectorZona = (raiz) => {
    const zona = campo(raiz, "Zona");
    assert(zona && zona.tagName === "SELECT", "la zona sigue siendo un número libre: " + (zona ? zona.tagName + (zona.type ? " " + zona.type : "") : "sin campo"));
    return zona;
  };
  const valoresZona = (sel) => [...sel.options].map((o) => o.value).filter((v) => v !== "");
  const quitarRol = (fx, rol) => { fx.data.devices.devices[0].links = fx.data.devices.devices[0].links.filter((l) => l.role !== rol); };

  await test("riego puntual: cero zonas instaladas no ofrece un número y no deja regar", () => conRiego(async (fx) => {
    limpiarPuntual();
    quitarRol(fx, "zona1");
    quitarRol(fx, "zona2");
    await abrir("riego", true);
    const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
    const zona = selectorZona(ahora);
    assert(valoresZona(zona).length === 0, "sin válvulas instaladas el selector ofrece " + valoresZona(zona).join(","));
    assert(regarAhora(ahora).disabled, "deja regar sin zonas instaladas");
    await abrir("riego-config", true);
    assert(!$('[data-zonas="instaladas"] [data-zona]'), "hay una zona bajo Instaladas sin válvula");
    assert(!filaZona(1), "la zona 1 sin salida y sin programa aparece en zonas");
    assert(!$('[data-zonas="sin-salida"]'), "una zona sin salida y sin programa aparece bajo Sin salida");
  }));

  await test("riego puntual: una zona instalada queda preseleccionada", () => conRiego(async (fx) => {
    fx.data.devices.devices[0].settings = [zonaMax(120)];  // Con 30 s el tope ya recorta «Regar 1 min»
    limpiarPuntual();
    quitarRol(fx, "zona2");
    await abrir("riego", true);
    const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
    const zona = selectorZona(ahora);
    assert(valoresZona(zona).join(",") === "1" && zona.value === "1", "la única zona no quedó preseleccionada: " + valoresZona(zona).join(",") + " valor " + zona.value);
    assert(![...zona.options].some((o) => o.value === ""), "con una sola zona el selector pide elegir");
    assert(regarAhora(ahora)?.textContent === "Regar 1 min" && !regarAhora(ahora).disabled, "Regar 1 min no está habilitado con la única zona");
    await abrir("riego-config", true);
    assert($('[data-zonas="instaladas"] [data-zona="1"]'), "la zona 1 no está entre las instaladas");
    assert(!$('[data-zonas="sin-salida"]'), "apareció el grupo sin salida sin programas guardados");
  }));

  await test("riego puntual: varias zonas se eligen y un programa sin salida no entra al selector", () => conRiego(async (fx) => {
    fx.data.devices.devices[0].settings = [zonaMax(120)];  // Con 30 s el tope ya recorta «Regar 1 min»
    limpiarPuntual();
    fx.data["irrigation/programs"] = {zones: [zonaPrograma(3, {enabled: true, flow_ml_min: 30, prime_s: 4})]};
    await abrir("riego", true);
    const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
    const zona = selectorZona(ahora);
    assert(valoresZona(zona).join(",") === "1,2", "el selector no es sólo las zonas instaladas: " + valoresZona(zona).join(","));
    assert(zona.value === "", "con varias zonas preseleccionó " + zona.value);
    assert(regarAhora(ahora).disabled, "deja regar sin elegir zona");
    await escribir(zona, 2);
    assert(!regarAhora(ahora).disabled, "elegir la zona 2 no habilitó Regar");
    await abrir("riego-config", true);
    assert($('[data-zonas="instaladas"] [data-zona="1"]') && $('[data-zonas="instaladas"] [data-zona="2"]'), "las zonas 1 y 2 no están juntas en instaladas");
    const sin = $('[data-zonas="sin-salida"] [data-zona="3"]');
    assert(sin && !$('[data-zonas="instaladas"] [data-zona="3"]'), "el programa de la zona 3 sin salida no quedó separado");
    assert($('[data-parte="instalacion"]', sin) && campo($('[data-parte="instalacion"]', sin), "Cebado (s)"), "el programa sin salida perdió la instalación");
  }));

  await test("riego puntual: sacar la salida deja el programa aparte, con la instalación, y fuera del selector", () => conRiego(async (fx) => {
    limpiarPuntual();
    delete drafts["zona:2:cebado"];
    fx.data["irrigation/programs"] = {zones: [zonaPrograma(2, {enabled: true, flow_ml_min: 40, prime_s: 8})]};
    quitarRol(fx, "zona2");
    await abrir("riego", true);
    const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
    const zona = selectorZona(ahora);
    assert(valoresZona(zona).join(",") === "1" && zona.value === "1", "retirar la zona 2 no dejó sólo la 1 preseleccionada: " + valoresZona(zona).join(",") + " valor " + zona.value);
    await abrir("riego-config", true);
    const fila = $('[data-zonas="sin-salida"] [data-zona="2"]');
    assert(fila && fila.textContent.includes("Falta asignar"), "el programa de la zona 2 no quedó en programas sin salida");
    const inst = $('[data-parte="instalacion"]', fila);
    assert(inst && campo(inst, "Cebado (s)").value === "8", "la instalación no conservó el cebado 8 al retirar la salida");
    assert($('[data-parte="instalacion"]', $('[data-zonas="instaladas"] [data-zona="1"]')), "la zona instalada perdió la instalación");
  }));

  await test("riego puntual: Regar arranca en 1 min y manda seconds 60; en segundos manda los segundos escritos y el botón lo dice", () => conRiego(async (fx) => {
    fx.data.devices.devices[0].settings = [zonaMax(120)];  // Con 30 s el tope ya recorta «Regar 1 min»
    limpiarPuntual();
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path === "irrigate") pidio.push(body); return null; };
    await abrir("riego", true);
    const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
    assert(regarAhora(ahora)?.textContent === "Regar 1 min", "Regar no arranca en 1 min: " + regarAhora(ahora)?.textContent);
    await escribir(selectorZona(ahora), 2);
    await clic(regarAhora(ahora));
    await until(() => pidio.length > 0, "el POST de Regar 1 min");
    assert(String(pidio[0].zone) === "2" && Number(pidio[0].seconds) === 60 && !("minutes" in pidio[0]) && !("ml" in pidio[0]),
      "Regar 1 min no mandó {zone:2, seconds:60}: " + JSON.stringify(pidio[0]));
    await until(() => $('[data-riego="ahora"]') !== ahora, "el redibujo tras Regar 1 min");
    const otra = $('[data-riego="ahora"]');
    await escribir(campo(otra, "Unidad"), "s");
    await escribir(campo(otra, "Cantidad"), 3);
    assert(regarAhora(otra).textContent === "Regar 3 s", "el botón no dice la cantidad: " + regarAhora(otra).textContent);
    pedidoRiego = null; // el primer pedido aceptado no se reconcilia: el fixture nunca arranca el riego
    await until(() => !regarAhora($('[data-riego="ahora"]')).disabled, "Regar habilitado tras el primer pedido");
    const otra2 = $('[data-riego="ahora"]');
    await clic(regarAhora(otra2));
    await until(() => pidio.length > 1, "el POST de la otra cantidad");
    assert(String(pidio[1].zone) === "2" && Number(pidio[1].seconds) === 3 && !("minutes" in pidio[1]) && !("ml" in pidio[1]),
      "la otra cantidad no mandó {zone:2, seconds:3}: " + JSON.stringify(pidio[1]));
  }));

  await test("riego puntual: ml sólo se habilita con el caudal de calibración", () => conRiego(async (fx) => {
    fx.data.devices.devices[0].settings = [zonaMax(120)];  // Con 30 s el tope ya recorta «Regar 1 min»
    limpiarPuntual();
    fx.data["irrigation/programs"] = {zones: [
      zonaPrograma(1, {flow_ml_min: 0}),
      zonaPrograma(2, {enabled: true, unit: "ml", flow_ml_min: 40})]};
    await abrir("riego", true);
    const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
    const ml = () => $('option[value="ml"]', ahora);
    const zona = selectorZona(ahora);
    await escribir(zona, 1);
    assert(ml().disabled, "ml está habilitado con caudal 0");
    assert(ahora.textContent.includes("Calibración"), "el motivo de ml no apunta a Calibración: " + ahora.textContent.slice(0, 400));
    await escribir(zona, 2);
    assert(!ml().disabled, "ml sigue deshabilitado con caudal 40");
    const unidad = $$("select", ahora).find((s) => s.querySelector('option[value="ml"]'));
    await escribir(unidad, "ml");
    await escribir(campo(ahora, "Cantidad"), 80);
    await escribir(zona, 1);
    assert(ml().disabled && regarAhora(ahora).disabled, "volver a la zona sin caudal dejó ml y Regar habilitados");
    await escribir(zona, 2);
    assert(!ml().disabled && !regarAhora(ahora).disabled, "volver a la zona con caudal no rehabilitó ml");
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path === "irrigate") pidio.push(body); return null; };
    await clic(regarAhora(ahora));
    await until(() => pidio.length > 0, "el POST irrigate en ml");
    assert(String(pidio[0].zone) === "2" && Number(pidio[0].ml) === 80 && !("seconds" in pidio[0]) && !("minutes" in pidio[0]),
      "ml no mandó {zone:2, ml:80}: " + JSON.stringify(pidio[0]));
  }));

  await test("riego puntual: con una corrida activa bloquea Regar y siguen Pausar y Parar", () => conRiego(async (fx) => {
    limpiarPuntual();
    fx.data.state.irrigation = {...(fx.data.state.irrigation || {}), running: true, zone: 1, stage: "pumping", remaining_s: 90, minutes: 2, queue: [], next: []};
    fx.data.state.shortcut = {active: false, actions: []};
    await abrir("riego", true);
    const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
    const pausar = () => boton(ahora, "Pausar"), parar = () => boton(ahora, "Parar riego");
    assert(pausar() && !pausar().disabled, "Pausar no está visible durante la corrida");
    assert(parar(), "Parar no está visible durante la corrida");
    await escribir(selectorZona(ahora), 2);
    const regar = regarAhora(ahora);
    const motivo = $("[data-bloqueo-regar]", ahora);
    assert(regar && regar.disabled, "Regar quedo habilitado con una corrida en curso");
    assert(motivo && !motivo.hidden && /riego en curso/.test(motivo.textContent), "falta el motivo: " + (motivo && motivo.textContent));
    assert(pausar() && !pausar().disabled && parar(), "el bloqueo ocultó Pausar o Parar");
  }));

  // «Agregar zona» ya no crea zonas sin válvula. Sigue sin aparecer con 8 zonas.
  await test("riego zonas: con 8 zonas a la vista no hay Agregar zona", () => conPrograma([1, 2, 3, 4, 5, 6, 7, 8].map((n) => zonaPrograma(n, {enabled: true})), async () => {
    await abrir("riego-config", true);
    await until(() => filaZona(8), "la zona 8");
    assert(!$('[data-riego="zonas"] [data-agregar-zona]'), "Agregar zona sigue con 8 zonas");
  }));

  // Una zona con programa cuya válvula ya no está sigue a la vista y dice que falta asignarla.
  await test("riego zonas: una zona con programa y sin válvula dice «Falta asignar»", () => conPrograma([zonaPrograma(1), zonaPrograma(2, {enabled: true})], async (fx) => {
    fx.data.devices.devices[0].links = fx.data.devices.devices[0].links.filter((l) => l.role !== "zona2");
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(2), "la zona 2 sin válvula");
    assert(/Falta asignar Zona 2/.test(fila.parentElement.textContent), "la zona sin válvula no dice que falta asignarla");
  }));

  await test("riego programa: Agregar bloque suma uno, Quitar lo saca, mínimo 1 y Guardar manda todos los bloques", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40})], async (fx) => {
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path === "irrigation/programs") pidio.push(body); return null; };
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    const bloques = () => $$("[data-bloque]", fila);
    const botonDe = (raiz, texto) => $$("button", raiz).find((b) => b.textContent === texto);
    assert(bloques().length === 1, "bloques al inicio: " + bloques().length);
    assert(botonDe(bloques()[0], "Quitar bloque").disabled, "Quitar bloque con un solo bloque no está deshabilitado");
    await clic(botonDe(fila, "Agregar bloque"));
    assert(bloques().length === 2, "Agregar bloque no sumó: " + bloques().length);
    await clic(botonDe(bloques()[1], "Quitar bloque"));
    assert(bloques().length === 1, "Quitar bloque no quitó: " + bloques().length);
    await clic(botonDe(fila, "Agregar bloque"));
    await clic(boton(fila, "Guardar"));
    await until(() => pidio.length > 0, "el POST irrigation/programs");
    const z = (pidio[0].zones || []).find((x) => Number(x.zone) === 1) || {};
    assert((z.blocks || []).length === 2, "Guardar no mandó los 2 bloques: " + (z.blocks || []).length);
  }));

  // Barra global: aparece al cambiar un bloque y se oculta al guardar. Con el codigo viejo no existe .barra-guardar en #app de riego: falla en el primer assert.
  await test("riego programa: cambiar un bloque muestra la barra Guardar cambios y guardar la oculta", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40})], async (fx) => {
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path === "irrigation/programs") pidio.push(body); return null; };
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    const barra = () => $("#app > .barra-guardar");
    assert(barra() && barra().hidden, "la barra Guardar cambios debe existir y estar oculta sin cambios");
    await escribir(campo($$("[data-bloque]", fila)[0], "Cantidad (s o ml por riego)"), "150");
    await until(() => (barra() && !barra().hidden ? true : null), "la barra Guardar cambios visible tras cambiar un bloque");
    await clic(guardarPantalla());
    await until(() => pidio.length > 0, "el POST irrigation/programs");
    await until(() => (barra() && barra().hidden ? true : null), "la barra Guardar cambios oculta tras guardar");
  }));

  // Borradores: guardar una zona borra sus claves zona:N: y no toca las de otra. Con el codigo viejo zona:1:cebado sigue en drafts: falla el until.
  await test("riego programa: guardar una zona borra sus borradores y deja los de otra zona", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40}), zonaPrograma(2, {enabled: true, flow_ml_min: 25})], async (fx) => {
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path === "irrigation/programs") pidio.push(body); return null; };
    drafts["zona:1:cebado"] = "7";
    drafts["zona:2:cebado"] = "9";
    try {
      await abrir("riego-config", true);
      const fila = await until(() => filaZona(1), "la fila de la zona 1");
      await clic(await until(() => boton(fila, "Guardar"), "el boton Guardar de la zona 1"));
      await until(() => pidio.length > 0, "el POST irrigation/programs");
      await until(() => (Object.keys(drafts).some((k) => k.startsWith("zona:1:")) ? null : true), "los borradores de la zona 1 borrados tras guardarla");
      assert(drafts["zona:2:cebado"] === "9", "guardar la zona 1 borró el borrador de la zona 2");
    } finally { delete drafts["zona:1:cebado"]; delete drafts["zona:2:cebado"]; }
  }));

  // Agregar bloque: arranca 60 min despues del fin del ultimo (120 + 4x120 + 60 = 660 min = 11 h). Con el codigo viejo el bloque nuevo toma el default: falla el assert de desde.
  await test("riego programa: Agregar bloque en una zona con uno arranca 60 min despues del fin y no avisa superposicion", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40})], async () => {
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    await clic(boton(fila, "Agregar bloque"));
    const bloques = $$("[data-bloque]", fila);
    assert(bloques.length === 2, "Agregar bloque no sumó: " + bloques.length);
    const desde = campo(bloques[1], "Desde (h tras prender la luz)");
    assert(desde && desde.value === "11", "el bloque nuevo debe arrancar a las 11 h: " + (desde && desde.value));
    assert(!/se superpone/.test(fila.textContent), "el bloque nuevo no debe superponerse con el 1 y no debe haber aviso");
  }));

  // Superposicion: aviso no bloqueante. [120, 480] y [360, 720] se cruzan. Guardar sigue habilitado y manda el POST.
  await test("riego programa: dos bloques superpuestos muestran el aviso y Guardar sigue habilitado", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40, blocks: [{count: 4, amount: 20, start_min: 120, every_min: 120}, {count: 4, amount: 20, start_min: 360, every_min: 120}]})], async (fx) => {
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path === "irrigation/programs") pidio.push(body); return null; };
    await abrir("riego-config", true);
    const fila = await until(() => (/El bloque 1 se superpone con el 2/.test(filaZona(1)?.textContent || "") ? filaZona(1) : null), "el aviso El bloque 1 se superpone con el 2 en la zona 1");
    assert(!boton(fila, "Guardar").disabled, "el aviso de superposicion no debe deshabilitar Guardar");
    await clic(boton(fila, "Guardar"));
    await until(() => pidio.length > 0, "el POST irrigation/programs pese a la superposicion");
  }));

  // Wrap: el ultimo arranca a 1200 min; el nuevo pasa de 1439 y toma 1200 (desde 20). Coincide con el ultimo, asi que hay superposicion y aviso (no bloquea).
  await test("riego programa: Agregar bloque despues de las 23:59 arranca a la hora del ultimo y avisa superposicion", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40, blocks: [{count: 4, amount: 120, start_min: 1200, every_min: 120}]})], async () => {
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    await clic(boton(fila, "Agregar bloque"));
    const bloques = $$("[data-bloque]", fila);
    assert(bloques.length === 2, "Agregar bloque no sumó: " + bloques.length);
    const desde = campo(bloques[1], "Desde (h tras prender la luz)");
    assert(desde && desde.value === "20", "el bloque nuevo debe arrancar a la hora del ultimo (20 h): " + (desde && desde.value));
    await until(() => (/El bloque 1 se superpone con el 2/.test(filaZona(1)?.textContent || "") ? true : null), "el aviso de superposicion tras agregar el bloque");
  }));

  // Frontera: el ultimo arranca 1195 min y cada 180 con 1 riego, asi que el nuevo seria 1435 (> 1434). Debe arrancar a la hora del ultimo (1195) y quedar en el rango del campo.
  // Con el umbral 1439 el nuevo seria 1435 (desde 23.92) y el validador lo marcaria: falla el assert de minutos.
  await test("riego programa: Agregar bloque cuyo fin cae entre 23.9 h y 23:59 arranca a la hora del ultimo y queda en rango", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40, blocks: [{count: 1, amount: 120, start_min: 1195, every_min: 180}]})], async () => {
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    await clic(boton(fila, "Agregar bloque"));
    const bloques = $$("[data-bloque]", fila);
    assert(bloques.length === 2, "Agregar bloque no sumó: " + bloques.length);
    const desde = campo(bloques[1], "Desde (h tras prender la luz)");
    assert(desde && Math.round(Number(desde.value) * 60) === 1195, "el bloque nuevo debe arrancar a la hora del ultimo (1195 min): " + (desde && desde.value));
    assert(Number(desde.value) <= 23.9, "el bloque nuevo queda fuera del rango del campo (23.9 h): " + desde.value);
  }));

  await test("riego programa: Copiar programa de otra zona carga unidad y bloques como borrador, sin POST hasta Guardar", () => conPrograma([zonaPrograma(1, {enabled: true, flow_ml_min: 40, prime_s: 10}),
    zonaPrograma(2, {enabled: true, flow_ml_min: 25, prime_s: 5, blocks: [{count: 2, amount: 300, start_min: 60, every_min: 240}]})], async (fx) => {
    const pidio = [];
    fx.interceptar = async (path, body) => { if (path === "irrigation/programs") pidio.push(body); return null; };
    await abrir("riego-config", true);
    const fila = await until(() => filaZona(1), "la fila de la zona 1");
    const origen = await until(() => $$("select", fila).find((s) => [...s.options].some((o) => o.value === "2")), "el selector de zona de origen en la zona 1");
    origen.value = "2";
    await clic(await until(() => boton(fila, "Copiar programa de…"), "el boton Copiar programa de… de la zona 1"));
    const bloques = $$("[data-bloque]", fila);
    assert(bloques.length === 1, "la zona 1 no quedó con el único bloque de la zona 2: " + bloques.length);
    const valor = (etiqueta) => campo(fila, etiqueta).value;
    assert(valor("Cantidad (s o ml por riego)") === "300" && valor("Riegos") === "2" && valor("Desde (h tras prender la luz)") === "1" && valor("Cada (h)") === "4",
      "el bloque copiado no tiene los valores de la zona 2: " + JSON.stringify(["300/2/1/4", valor("Cantidad (s o ml por riego)"), valor("Riegos"), valor("Desde (h tras prender la luz)"), valor("Cada (h)")]));
    assert(campo(fila, "Unidad").value === "s", "la unidad no se copió");
    assert(campo(fila, "Cebado (s)").value === "10" && campo(fila, "Caudal (ml/min por gotero)").value === "40", "copiar cambió el cebado o el caudal de la zona 1");
    assert(pidio.length === 0, "Copiar mandó POST antes de Guardar");
    await clic(boton(fila, "Guardar"));
    await until(() => pidio.length > 0, "el POST irrigation/programs");
    const z = (pidio[0].zones || []).find((x) => Number(x.zone) === 1) || {};
    assert((z.blocks || []).length === 1 && Number(z.blocks[0].amount) === 300 && Number(z.blocks[0].count) === 2 && Number(z.prime_s) === 10 && Number(z.flow_ml_min) === 40,
      "Guardar no manda lo copiado con el cebado y el caudal de la zona 1: " + JSON.stringify(z));
  }));

  await test("riego programa: program_note del state se muestra arriba de la pantalla", () => conPrograma([zonaPrograma(1)], async (fx) => {
    fx.data.state.irrigation = {today: [], next: [], program_note: "Zona 2 tiene programa sin salida"};
    await abrir("riego", true);
    const nota = await until(() => $('[data-riego="nota"]'), "la nota del programa");
    assert(nota.textContent.includes("Zona 2 tiene programa sin salida"), "nota: " + nota.textContent);
    assert($(".riego-pestanas").nextElementSibling === nota, "la nota no está debajo de las pestañas");
  }));

  await test("riego ajustes: el Avanzado se llama Caudal y chequeo de flujo y sigue con data-riego avanzado", () => conPruebasRiego(async () => {
    await abrir("riego-config/instalacion", true);
    const av = await until(() => $('[data-riego="avanzado"]'), "el Avanzado de Riego");
    assert(av.tagName === "DETAILS", "no es un details: " + av.tagName);
    const resumen = av.querySelector("summary");
    assert(resumen?.textContent === "Caudal y chequeo de flujo", "el resumen dice: " + JSON.stringify(resumen?.textContent));
  }));

  await test("riego presostato: el select de presostato en Ajustes ofrece Sí o No", () => conPruebasRiego(async () => {
    await abrir("riego-config/instalacion", true);
    const ajustes = await until(() => $('[data-riego="ajustes"]'), "la tarjeta ajustes");
    const sel = await until(() => campo(ajustes, "La bomba tiene presostato"), "el select de presostato");
    assert(sel.tagName === "SELECT", "no es un select: " + sel.tagName);
    const textos = [...sel.options].map((o) => o.textContent.trim());
    assert(textos.length === 2 && textos.includes("Sí") && textos.includes("No"), "opciones: " + textos.join(", "));
  }));

  await test("riego presostato: el select arranca en No sin presostato y en Sí con presostato del state", async () => {
    await conPruebasRiego(async () => {
      await abrir("riego-config/instalacion", true);
      const ajustes = await until(() => $('[data-riego="ajustes"]'), "la tarjeta ajustes");
      const sel = await until(() => campo(ajustes, "La bomba tiene presostato"), "el select de presostato");
      assert(sel.selectedOptions[0]?.textContent.trim() === "No", "sin presostato arranca en " + sel.selectedOptions[0]?.textContent);
    });
    await conPruebasRiego(async () => {
      await abrir("riego-config/instalacion", true);
      const ajustes = await until(() => $('[data-riego="ajustes"]'), "la tarjeta ajustes");
      const sel = await until(() => campo(ajustes, "La bomba tiene presostato"), "el select de presostato");
      assert(sel.selectedOptions[0]?.textContent.trim() === "Sí", "con presostato arranca en " + sel.selectedOptions[0]?.textContent);
    }, {pressure_switch: true});
  });

  await test("riego presostato: la ayuda dice qué hace la bomba con presostato y sin presostato", () => conPruebasRiego(async () => {
    await abrir("riego-config/instalacion", true);
    const ajustes = await until(() => $('[data-riego="ajustes"]'), "la tarjeta ajustes");
    const ayuda = "Con presostato la bomba queda prendida y cada riego sólo abre la válvula. Sin presostato, cada riego abre la válvula y prende la bomba.";
    assert(ajustes.textContent.includes(ayuda), "falta la ayuda del presostato");
  }));

  await test("riego ajustes: con un solo equipo sus ajustes van sin título (no hay a quién distinguir)", () => conPruebasRiego(async () => {
    await abrir("riego-config/instalacion", true);
    const ajustes = await until(() => $('[data-riego="ajustes"]'), "la tarjeta ajustes");
    await until(() => ajustes.querySelector(".equipo-riego"), "los ajustes del equipo");
    assert(!ajustes.querySelector(".equipo-riego > h3"), "con un solo equipo repite su nombre: " + ajustes.querySelector(".equipo-riego > h3")?.textContent);
  }));

  await test("riego presostato: Guardar en Ajustes manda irrigation/pump con pressure_switch true", () => conPruebasRiego(async (fx, pidio) => {
    await abrir("riego-config/instalacion", true);
    const ajustes = await until(() => $('[data-riego="ajustes"]'), "la tarjeta ajustes");
    const sel = await until(() => campo(ajustes, "La bomba tiene presostato"), "el select de presostato");
    const si = [...sel.options].find((o) => o.textContent.trim() === "Sí");
    assert(si, "no hay opción Sí");
    sel.value = si.value;
    sel.dispatchEvent(new Event("change", {bubbles: true}));
    await sleep(30);
    const guardar = guardarDe(sel);
    assert(guardar, "no hay Guardar junto al select de presostato");
    await clic(guardar);
    await until(() => pidio.some((p) => p.path === "irrigation/pump"), "el POST irrigation/pump");
    const body = pidio.find((p) => p.path === "irrigation/pump").body;
    assert(body.pressure_switch === true, "POST irrigation/pump inesperado: " + JSON.stringify(body));
  }));

  // Avanzado en Ajustes (flow_check_s, flow_min, grace_s) y Hoy con today_zones como estimado.
  const avanzadoRiego = async () => {
    const av = await until(() => $('[data-riego="avanzado"]'), "el Avanzado de Riego");
    if (!av.open) await clic($("summary", av));
    return av;
  };

  const SETTINGS_BASE = {flow_check_s: 20, flow_min: 0.5, grace_s: 300};

  await test("riego avanzado: Guardar manda sólo el ajuste que cambió y no pisa los demás", () => conPruebasRiego(async (fx, pidio) => {
    await abrir("riego-config/instalacion", true);
    const av = await avanzadoRiego();
    const flujo = await until(() => campo(av, "Chequeo de flujo (s)"), "el campo chequeo de flujo");
    assert(flujo.value === "20", "no muestra el valor del master: " + flujo.value);
    flujo.value = "45";
    flujo.dispatchEvent(new Event("input", {bubbles: true}));
    await sleep(30);
    const guardar = guardarDe(flujo);
    assert(guardar && !guardar.disabled, "Guardar no quedó habilitado con 45 s");
    await clic(guardar);
    await until(() => pidio.some((p) => p.path === "irrigation/settings"), "el POST irrigation/settings");
    const body = pidio.find((p) => p.path === "irrigation/settings").body;
    assert(body.flow_check_s === 45 && !("flow_min" in body) && !("grace_s" in body), "POST inesperado: " + JSON.stringify(body));
  }, SETTINGS_BASE));

  await test("riego avanzado: un valor fuera de rango deshabilita Guardar y no manda nada", () => conPruebasRiego(async (fx, pidio) => {
    await abrir("riego-config/instalacion", true);
    const av = await avanzadoRiego();
    const margen = await until(() => campo(av, "Margen de vencido (s)"), "el campo margen de vencido");
    margen.value = "4000";
    margen.dispatchEvent(new Event("input", {bubbles: true}));
    await sleep(30);
    assert(guardarDe(margen).disabled, "Guardar no quedó deshabilitado con 4000 s");
    assert(!pidio.length, "mandó POST con un valor fuera de rango: " + JSON.stringify(pidio));
  }, SETTINGS_BASE));

  await test("riego hoy: today_zones se muestra como estimado y dice sin caudal si ml es null", () => conPruebasRiego(async () => {
    await abrir("riego", true);
    const hoy = await until(() => $('[data-riego="hoy"]'), "la tarjeta Hoy");
    // cantidadTxt separa número y unidad con NBSP: se normalizan los espacios para comparar el texto legible.
    const texto = hoy.textContent.replace(/\s+/g, " ");
    assert(/estimado/i.test(texto), "Hoy no dice estimado: " + texto);
    assert(texto.includes("Zona 1") && texto.includes("estimado 600 ml"), "falta la zona 1 con ml estimado: " + texto);
    assert(texto.includes("Zona 2") && texto.includes("sin caudal"), "falta sin caudal en la zona 2: " + texto);
  }, {today_zones: [{zone: 1, s: 120, ml: 600}, {zone: 2, s: 60, ml: null}]}));

  await test("riego presostato: el editor de reglas no ofrece salidas de riego como accion", () => conRiego(async (fx) => {
    const salidaCuarto = (key) => ({key, climate: false, on: false, observed: false, manual: false, manual_cmd: null,
      manual_remaining_s: null, owner: "base", cause: "", since_s: 2});
    fx.data.state.outputs.push(salidaCuarto("clima1/rele"));
    fx.data.state.irrigation = {today: [], next: [], pressure_switch: false, test: null, running: null,
      outputs: ["riego/bomba", "riego/zona1", "riego/zona2"]};
    fx.data.rules = {rules: [{id: "accion-riego", name: "", enabled: true, when: {kind: "time", at: "12:00"}, if: [],
      do: [{kind: "switch", output: "clima1/rele", on: true, minutes: 5}, {kind: "dim", output: "clima1/rele", percent: 50, ramp_min: 0}]}]};
    await abrir("reglas");
    const sels = await until(() => {
      const v = $$("#app label").filter((x) => x.firstChild?.textContent === "Equipo").map((x) => x.nextElementSibling).filter((x) => x?.tagName === "SELECT");
      return v.length >= 2 ? v : null;
    }, "los dos selectores de equipo de la regla");
    for (const sel of sels) {
      const v = opciones(sel);
      assert(v.includes("clima1/rele"), "la acción no ofrece la salida de la sala: " + v.join(", "));
      for (const k of ["riego/bomba", "riego/zona1", "riego/zona2"]) assert(!v.includes(k), "la acción ofrece " + k + ": " + v.join(", "));
    }
  }));

  await test("riego prueba: la tarjeta probar va al final con un botón por zona y uno para la bomba", () => conPruebasRiego(async () => {
    await abrir("riego-config/instalacion", true);
    const card = await until(probarCard, "la tarjeta probar");
    const ids = tarjetasRiego().map((e) => e.dataset.riego);
    assert(ids[ids.length - 1] === "probar", "probar no va al final: " + ids.join(","));
    for (const t of ["Abrir zona 1 sin bomba", "Abrir zona 2 sin bomba", "Probar bomba sin válvula"]) assert(botonDe(card, t), "falta el botón " + t);
    assert(card.textContent.includes(AVISO_BOMBA), "falta el aviso de la bomba sin válvula");
  }));

  await test("riego prueba: Abrir zona 1 sin bomba manda irrigation/test con zone y 30 s por defecto", () => conPruebasRiego(async (fx, pidio) => {
    await abrir("riego-config/instalacion", true);
    const card = await until(probarCard, "la tarjeta probar");
    const seg = await until(() => campo(probarCard(), "Segundos con la zona abierta", 0), "los segundos de la zona 1");
    assert(Number(seg.value) === 30, "default de la zona: " + seg.value);
    await clic(botonDe(probarCard(), "Abrir zona 1 sin bomba"));
    await until(() => pidio.some((p) => p.path === "irrigation/test"), "el POST irrigation/test");
    const b = pidio.find((p) => p.path === "irrigation/test").body;
    assert(Number(b.zone) === 1 && Number(b.seconds) === 30 && !("pump" in b), "POST irrigation/test inesperado: " + JSON.stringify(b));
  }));

  await test("riego prueba: los segundos escritos en la zona 2 viajan en su POST", () => conPruebasRiego(async (fx, pidio) => {
    await abrir("riego-config/instalacion", true);
    await until(probarCard, "la tarjeta probar");
    await escribir(campo(probarCard(), "Segundos con la zona abierta", 1), 12);
    await clic(botonDe(probarCard(), "Abrir zona 2 sin bomba"));
    await until(() => pidio.some((p) => p.path === "irrigation/test"), "el POST irrigation/test");
    const b = pidio.find((p) => p.path === "irrigation/test").body;
    assert(Number(b.zone) === 2 && Number(b.seconds) === 12 && !("pump" in b), "POST irrigation/test inesperado: " + JSON.stringify(b));
  }));

  await test("riego prueba: Probar bomba sin válvula manda {pump: true, seconds: 3} por defecto", () => conPruebasRiego(async (fx, pidio) => {
    await abrir("riego-config/instalacion", true);
    const seg = await until(() => probarCard() && campo(probarCard(), "Segundos de bomba"), "los segundos de la bomba");
    assert(Number(seg.value) === 3, "default de la bomba: " + seg.value);
    await clic(botonDe(probarCard(), "Probar bomba sin válvula"));
    await until(() => pidio.some((p) => p.path === "irrigation/test"), "el POST irrigation/test");
    const b = pidio.find((p) => p.path === "irrigation/test").body;
    assert(b.pump === true && Number(b.seconds) === 3 && !("zone" in b), "POST irrigation/test inesperado: " + JSON.stringify(b));
  }));

  await test("riego prueba: zona fuera de 1 a 300 s y bomba fuera de 1 a 10 s deshabilitan su botón", () => conPruebasRiego(async () => {
    await abrir("riego-config/instalacion", true);
    await until(probarCard, "la tarjeta probar");
    const off = (t) => botonDe(probarCard(), t).disabled;
    await escribir(campo(probarCard(), "Segundos con la zona abierta", 0), 300);
    await until(() => !off("Abrir zona 1 sin bomba"), "300 s aceptados en la zona");
    await escribir(campo(probarCard(), "Segundos con la zona abierta", 0), 301);
    await until(() => off("Abrir zona 1 sin bomba"), "301 s bloquea la zona");
    await escribir(campo(probarCard(), "Segundos con la zona abierta", 0), 0);
    await until(() => off("Abrir zona 1 sin bomba"), "0 s bloquea la zona");
    await escribir(campo(probarCard(), "Segundos de bomba"), 10);
    await until(() => !off("Probar bomba sin válvula"), "10 s aceptados en la bomba");
    await escribir(campo(probarCard(), "Segundos de bomba"), 11);
    await until(() => off("Probar bomba sin válvula"), "11 s bloquea la bomba");
  }));

  await test("riego prueba: con presostato, Probar bomba queda deshabilitada con su motivo y la zona sigue", () => conPruebasRiego(async () => {
    await abrir("riego-config/instalacion", true);
    const card = await until(probarCard, "la tarjeta probar");
    const bomba = await until(() => botonDe(probarCard(), "Probar bomba sin válvula"), "el botón de la bomba");
    assert(bomba.disabled, "la bomba se puede probar con presostato");
    assert(/presostato/i.test(sinControles(card)), "no dice por qué la bomba está deshabilitada");
    assert(!botonDe(probarCard(), "Abrir zona 1 sin bomba").disabled, "la zona quedó deshabilitada con presostato");
  }, {pressure_switch: true}));

  await test("riego prueba: con riego en curso, los botones de prueba quedan deshabilitados", () => conPruebasRiego(async () => {
    await abrir("riego-config/instalacion", true);
    await until(() => probarCard() && botonDe(probarCard(), "Probar bomba sin válvula")?.disabled, "la bomba deshabilitada con riego en curso");
    assert(botonDe(probarCard(), "Abrir zona 1 sin bomba").disabled, "la zona se puede probar con riego en curso");
  }, {running: {zone: 1, remaining_s: 20}}));

  await test("riego prueba: con una prueba en curso no se puede arrancar otra", () => conPruebasRiego(async () => {
    await abrir("riego-config/instalacion", true);
    await until(() => probarCard() && botonDe(probarCard(), "Abrir zona 1 sin bomba")?.disabled, "la zona deshabilitada durante la prueba");
    assert(botonDe(probarCard(), "Probar bomba sin válvula").disabled, "la bomba se puede arrancar durante la prueba");
  }, {test: {kind: "zone", zone: 2, remaining_s: 17}}));

  await test("riego prueba: una prueba de zona en curso dice qué zona y cuánto falta, y Cortar prueba la para", () => conPruebasRiego(async (fx, pidio) => {
    await abrir("riego-config/instalacion", true);
    const estado = await until(() => { const t = probarCard() && sinControles(probarCard()).replace(AVISO_BOMBA, ""); return t && /\b17\b/.test(t) ? t : null; }, "la prueba en curso con 17 s");
    assert(/zona 2[^]*\b17\b|\b17\b[^]*zona 2/i.test(estado), "no dice qué zona ni cuánto falta: " + estado);
    await clic(botonDe(probarCard(), "Parar prueba"));
    await until(() => pidio.some((p) => p.path === "irrigation/test/stop"), "el POST irrigation/test/stop");
  }, {test: {kind: "zone", zone: 2, remaining_s: 17}}));

  await test("riego prueba: una prueba de bomba en curso se nombra como bomba con sus segundos", () => conPruebasRiego(async () => {
    await abrir("riego-config/instalacion", true);
    const estado = await until(() => { const t = probarCard() && sinControles(probarCard()).replace(AVISO_BOMBA, ""); return t && /\b4\b/.test(t) ? t : null; }, "la prueba de bomba en curso con 4 s");
    assert(/bomba/i.test(estado) && /\b4\b/.test(estado), "no dice que es la bomba y cuánto falta: " + estado);
  }, {test: {kind: "pump", zone: 0, remaining_s: 4}}));

  await test("riego sin asignar abre Configurar salidas del nodo identificado", () => conDiseno(async (fx) => {
    const id = "riego-registro";
    fx.data.devices.devices = [{...fx.data.devices.devices[0], id, kind: "riego", seen: ["switch/Bomba", "switch/Zona 1"], links: []}];
    fx.data.state.outputs = [];
    fx.data.state.irrigation = {...fx.data.state.irrigation, outputs: [], running: false, test: false, queue: []};
    await abrir("riego");
    const enlace = $("[data-riego-vacio] a");
    assert(enlace?.textContent.includes("Configurar salidas") && enlace.hash.includes(id), "falta el destino a la configuración del nodo");
    await clic(enlace);
    const panel = await until(() => $(`[data-device-id="${id}"] [data-editor-salidas]`) , "el editor del nodo");
    assert(visible(panel) && !fx.llamadas.some(({path}) => path.startsWith("devices/")), "el destino no abre el editor o envía un cambio");
  }));
