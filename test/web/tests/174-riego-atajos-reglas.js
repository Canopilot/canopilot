  await test("la zona nueva requiere cantidad y horario o un programa copiado", () => conRiego(async (fx) => {
    fx.data["irrigation/programs"] = {zones: [{zone: 1, enabled: true, unit: "s", flow_ml_min: 0, prime_s: 0,
      blocks: [{count: 2, amount: 35, start_min: 0, every_min: 60}]}]};
    // Una zona nueva nace de asignar su válvula: la 3 llega instalada y sin programa guardado.
    const riego = fx.data.devices.devices[0];
    fx.data.state.outputs.push({...fx.data.state.outputs[2], key: "riego/zona3"});
    riego.seen.push("switch/Zona 3");
    riego.links.push({entity: "switch/Zona 3", key: "riego/zona3", role: "zona3"});
    await abrir("riego-config");
    const zona = await until(() => $('[data-zona="3"]'), "la zona nueva");
    $("details.editor", zona).open = true;
    const campos = ["amount", "count", "start_min", "every_min"].map((k) => $('[data-campo="block:0:' + k + '"]', zona));
    assert(campos.every((c) => c.value === ""), "la zona nueva trae valores: " + campos.map((c) => c.value).join(", "));
    await cambiarAtajo($('[data-campo="enabled"]', zona), "si");
    const guardar = boton(zona, "Guardar");
    for (const [i, campo] of campos.entries()) {
      assert(guardar.disabled && campo.getAttribute("aria-invalid") === "true", "Guardar permite dejar vacío " + campo.dataset.campo);
      await escribir(campo, [35, 2, 0, 1][i]);
    }
    assert(!guardar.disabled, "completar el horario, incluida la hora 0, no habilita Guardar");
    await escribir(campos[0], "");
    await clic(boton(zona, "Copiar programa de…"));
    assert(!guardar.disabled && campos.map((c) => c.dataset.campo).every((k, i) => $('[data-campo="' + k + '"]', zona).value === ["35", "2", "0", "1"][i]),
      "copiar un programa completo no llena los campos o no habilita Guardar");
    await clic(guardar);
    const guardado = fx.llamadas.find((x) => x.path === "irrigation/programs")?.body.zones.find((z) => z.zone === 3);
    assert(guardado?.enabled && JSON.stringify(guardado.blocks) === JSON.stringify(fx.data["irrigation/programs"].zones[0].blocks),
      "el programa copiado no llegó al guardar: " + JSON.stringify(guardado));
  }));

  await test("con cero zonas instaladas Programas muestra un solo aviso y Hoy mantiene el alta", () => conRiego(async (fx) => {
    fx.data.devices = {devices: []};
    fx.data.state.outputs = [];
    fx.data.state.irrigation = {...fx.data.state.irrigation, running: false, test: null, queue: [], outputs: []};
    fx.data["irrigation/programs"] = {zones: [], programs_by_phase: true, phase_programs: {vege: {zones: []}}};
    await abrir("riego");
    assert(visible($("[data-riego-vacio]")) && !/Rige ahora/.test($("#app").innerText), "Hoy indica un programa vigente o perdió el acceso a Equipos");
    await abrir("riego-config");
    const programa = $('[data-riego="programa"]'), texto = $("#app").innerText;
    assert(/Sin zonas instaladas/.test(programa.innerText) && !/Rige ahora/.test(texto), "Programas anuncia vigencia sin zonas: " + programa.innerText);
    assert((texto.match(/Sin zonas instaladas/g) || []).length === 1, "se repite el aviso de zonas sin instalar");
  }));

  await test("el atajo nuevo exige elegir destino, acción, minutos y porcentaje", () => conAtajos(async (ctx) => {
    await abrir("atajos");
    await clic($("[data-shortcut-add]"));
    const tarjeta = $$("[data-shortcut-editor]").at(-1);
    const minutos = $("[data-shortcut-minutes]", tarjeta);
    assert(minutos.value === "", "los minutos vienen elegidos: " + minutos.value);
    await escribir($("[data-shortcut-name]", tarjeta), "Bajar luz");
    await clic($("[data-shortcut-action-add]", tarjeta));
    const fila = $(".atajo-accion", tarjeta);
    const [destino, accion] = $$("select", fila);
    const nivel = $("[data-shortcut-percent]", fila);
    const guardar = $(".barra-guardar button");
    assert(destino.value === "" && accion.value === "" && nivel.value === "", "la acción nueva trae valores");
    assert(guardar.disabled && minutos.getAttribute("aria-invalid") === "true", "permite guardar sin minutos");
    await escribir(minutos, 20);
    assert(guardar.disabled && destino.getAttribute("aria-invalid") === "true", "permite guardar sin destino");
    await cambiarAtajo(destino, "luz");
    assert(accion.value === "" && guardar.disabled && accion.getAttribute("aria-invalid") === "true", "elegir destino preselecciona la acción");
    await cambiarAtajo(accion, "level");
    assert(nivel.value === "" && guardar.disabled && nivel.getAttribute("aria-invalid") === "true", "regular luz trae un porcentaje o permite dejarlo vacío");
    assert(ctx.posts.length === 0, "se guardó una acción incompleta");
    await escribir(nivel, 42);
    assert(!guardar.disabled, "un atajo completo queda bloqueado");
    await clic(guardar);
    const ultimo = ctx.posts.at(-1), nuevo = ultimo?.body.shortcuts.at(-1);
    assert(ultimo?.path === "shortcuts" && nuevo?.minutes === 20 && JSON.stringify(nuevo.actions) === '[{"target":"luz","do":"level","percent":42}]',
      "no guardó la acción elegida: " + JSON.stringify(nuevo));
  }));

  await test("el resumen de una regla cerrada muestra el objetivo de CO₂", () => conDiseno(async (fx) => {
    fx.data.controllers.controllers[0] = {...fx.data.controllers.controllers[0], id: "co2-ux", variable: "co2", name: "CO₂"};
    fx.data.rules.rules[0].do = [{kind: "target", controller: "co2-ux", phase: "vege", day: 1200}];
    await abrir("reglas", true);
    const editor = $('[data-regla="regla-diseno"] details.editor');
    assert(editor && !editor.open, "la regla no está cerrada");
    const frase = $("summary .frase-regla", editor);
    assert(visible(frase) && /objetivo de CO₂ a 1200\s+ppm/.test(frase.textContent), "resumen: " + frase.textContent);
  }));

  await test("el interruptor de Ambiente queda a la derecha del título y el estado debajo", () => conDiseno(async (fx) => {
    const humedad = fx.data.controllers.controllers[0];
    humedad.name = "Deshumidificador";
    fx.data.controllers.controllers.push({...humedad, id: "co2-ux", variable: "co2", name: "CO₂",
      outputs: [{role: "co2_valvula", direction: "raises"}]});
    fx.data.state.controllers.push({id: "co2-ux", variable: "co2", value: 1000, target: 1200, why: "in_band", active: true});
    await abrir("controladores");
    for (const id of ["control-diseno", "co2-ux"]) {
      const card = $('[data-control="' + id + '"]');
      const titulo = $(".control-titulo h2", card), sw = $('input[type="checkbox"]', card), estado = $(".estado-control", card);
      assert(visible(titulo) && visible(sw) && visible(estado), id + " perdió el título, interruptor o estado");
      const a = titulo.getBoundingClientRect(), b = sw.getBoundingClientRect(), c = estado.getBoundingClientRect();
      assert(b.left >= a.right && b.top < a.bottom && b.bottom > a.top, id + " no tiene el interruptor a la derecha del título");
      assert(c.top >= Math.max(a.bottom, b.bottom) - 1, id + " muestra el estado en la fila del título");
    }
  }));
