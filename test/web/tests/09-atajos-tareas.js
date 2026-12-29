// Atajos y tareas.

  await test("atajos portada: íconos con nombres, reemplazo, Stop y arranque desde cero", () => conAtajos(async (ctx) => {
    await abrir("estado");
    assert($$(".atajos > button .atajo-nombre").map((b) => b.textContent).join("|") === "Estoy en la sala|Fumigar", "los botones perdieron los nombres: " + $(".atajos").textContent);
    assert(!$(".atajos input") && !/Extender/.test($(".atajos").textContent), "sobrevivió el formulario de presencia");
    await clic(botonAtajo("presencia"));
    await ordenAtajo(ctx, $('[data-atajo-lanzar="presencia"]'));
    assert(botonAtajo("presencia").getAttribute("aria-pressed") === "true" && $(".cuenta-atajo", botonAtajo("presencia"))?.textContent === "15:00", "no arrancó la cuenta");
    assert(ctx.posts[0].path === "shortcut" && JSON.stringify(ctx.posts[0].body) === '{"id":"presencia"}', "no manda sólo id");
    await clic(botonAtajo("fumigar"));
    await ordenAtajo(ctx, $('[data-atajo-lanzar="fumigar"]'));
    assert(ctx.state.shortcut.id === "fumigar" && !botonAtajo("presencia").classList.contains("activo") && $(".cuenta-atajo", botonAtajo("fumigar"))?.textContent === "30:00", "no reemplazó al activo");
    ctx.state.shortcut.remaining_s = 4;
    await ordenAtajo(ctx, botonAtajo("fumigar"));
    assert(ctx.posts[2].path === "shortcut/stop" && JSON.stringify(ctx.posts[2].body) === "{}" && $(".atajo-nombre", botonAtajo("fumigar")).textContent === "Fumigar", "Stop no terminó el atajo");
    await clic(botonAtajo("fumigar"));
    await ordenAtajo(ctx, $('[data-atajo-lanzar="fumigar"]'));
    assert(/30:00/.test(botonAtajo("fumigar").textContent) && ctx.posts[3].body.id === "fumigar", "el nuevo arranque reutilizó el restante");
  }));

  await test("atajos portada: combina íconos elegidos, iniciales y acceso a Control", () => conAtajos(async (ctx) => {
    ctx.config[0].icon = "mano";
    ctx.config[1].icon = "futuro";
    const nombreLargo = "Ventilar la sala antes de entrar";
    const tasks = [
      {id: "riego-grid", name: "Regar", path: "irrigate", body: {zone: 1, seconds: 30}},
      {id: "luz-grid", name: "Apagar luz", path: "manual", body: {output: "atajo/luz", on: false, minutes: 10, icon: "lampara"}},
      {id: "icono-grid", name: nombreLargo, path: "manual", icon: "termometro", body: {output: "atajo/ventilador", on: true, minutes: 10}},
    ];
    await conGets({tasks: {tasks}}, async () => {
      await abrir("estado");
      const card = $('[data-portada="atajos"]');
      assert(card?.classList.contains("card") && $("h2", card).textContent === "Atajos" && !tarjeta("Tareas guardadas") && !$("[data-task-id]", card), "Estado sigue mezclando tareas en Atajos");
      assert($$("[data-icono]", card).map((e) => e.dataset.icono).join() === "mano,+", "íconos u orden incorrectos");
      const titulo = $(".atajo-nombre", botonAtajo("presencia"));
      const estiloTitulo = getComputedStyle(titulo);
      assert(estiloTitulo.webkitLineClamp === "2" && estiloTitulo.overflow === "hidden", "el título de la baldosa no admite dos líneas");
      assert($(".atajo-inicial", botonAtajo("fumigar"))?.textContent === "F" && !botonAtajo("fumigar").querySelector("svg"), "un ícono desconocido no cayó a la inicial");
      const boton = $("[data-atajos-agregar]", card);
      assert(boton === [...$(".atajos", card).children].filter((e) => !e.hidden).pop(), "+ no es el último ícono");
      await clic(boton);
      await until(() => editorAtajo("presencia"), "Control › Atajos");
    });
  }));

  await test("atajos editor: elegir y quitar un ícono persiste sin ejecutar", () => conAtajos(async (ctx) => {
    const selector = () => $(".selector-icono", editorAtajo("fumigar"));
    const opcion = (valor) => $('input[value="' + valor + '"]', selector());
    const guardado = () => ctx.config.find((a) => a.id === "fumigar");
    await abrir("control/atajos/fumigar");
    assert($$('input[type="radio"]', selector()).length === 11 && opcion("").checked, "faltan las diez opciones y Sin ícono");
    await clic(opcion("mano").parentElement);
    assert(opcion("mano").checked && !$(".barra-guardar").hidden, "elegir ícono no marcó el cambio");
    await clic($(".barra-guardar button"));
    assert(guardado().icon === "mano", "el atajo no guardó el ícono");
    await abrir("estado");
    assert($('[data-icono="mano"]', botonAtajo("fumigar")), "Estado no muestra el ícono del atajo");
    await abrir("control/atajos/fumigar");
    assert(opcion("mano").checked, "el editor no releyó el ícono");
    await clic(opcion("").parentElement);
    await clic($(".barra-guardar button"));
    assert(!Object.hasOwn(guardado(), "icon") && ctx.posts.length === 2 && ctx.posts.every((p) => p.path === "shortcuts"), "quitar ícono dejó datos o ejecutó el atajo");
    await abrir("estado");
    assert($(".atajo-inicial", botonAtajo("fumigar"))?.textContent === "F", "no volvió la inicial");
  }));

  await test("atajos portada: mantener apretado abre el plegable de edición sin lanzar la orden", () => conAtajos(async (ctx) => {
    await abrir("estado");
    const boton = botonAtajo("fumigar");
    boton.dispatchEvent(new PointerEvent("pointerdown", {pointerId: 1, pointerType: "touch", isPrimary: true, button: 0}));
    await until(() => location.hash === "#control/atajos/fumigar", "el destino de la pulsación larga");
    boton.click();
    await until(() => editorAtajo("fumigar")?.open, "el editor del atajo desplegado");
    assert(!ctx.posts.length && !$("[data-atajo-lanzar]"), "la pulsación larga lanzó el atajo");
  }));

  await test("atajos portada: una tarea manual usa el ícono guardado y el segundo toque restaura el control", () => conAtajos(async (ctx) => {
    const output = ctx.state.outputs.find((o) => o.key === "atajo/ventilador");
    const tasks = [{id: "manual-grid", name: "Ventilar", path: "manual", body: {output: output.key, on: true, minutes: 10}}];
    const f0 = window.fetch, llamados = [];
    window.fetch = (u, o = {}) => {
      const ruta = String(u).split("/cp/api/")[1];
      const responder = (x) => Promise.resolve(new Response(JSON.stringify(x)));
      if (ruta === "tasks") {
        if (o.method === "POST") tasks.splice(0, tasks.length, ...JSON.parse(o.body).tasks);
        return responder({tasks});
      }
      if (ruta === "tasks/run" && o.method === "POST") {
        llamados.push(ruta);
        const {task} = JSON.parse(o.body);
        assert(task.icon === "lampara" && !Object.hasOwn(task.body, "icon"), "el ícono escapó de los metadatos de la tarea");
        Object.assign(output, {manual: true, manual_cmd: {on: true}, manual_remaining_s: 600});
        return responder({ok: true});
      }
      if (ruta === "auto" && o.method === "POST") {
        llamados.push(ruta);
        Object.assign(output, {manual: false, manual_cmd: null, manual_remaining_s: null});
        return responder({ok: true});
      }
      return f0(u, o);
    };
    const fila = () => $('[data-saved-tasks] [data-task-id="manual-grid"]');
    const ejecutar = () => $$("button", fila()).find((b) => b.textContent === "Ejecutar una vez");
    const deshacer = () => $("[data-deshacer-tarea]", fila());
    try {
      await abrir("control/tareas/manual-grid");
      await until(() => visible($(".tareas-editor")), "el editor de la tarea");
      const opcion = (valor) => $('.tareas-editor .selector-icono input[value="' + valor + '"]');
      const guardarIcono = () => clic($$(".tareas-editor button").find((b) => b.textContent === "Guardar cambios"));
      assert(opcion("").checked, "una tarea sin ícono no abrió en Sin ícono");
      await clic(opcion("lampara").parentElement);
      const accion = campo($(".tareas-editor"), "Estado");
      accion.dispatchEvent(new Event("change", {bubbles: true}));
      await until(() => !accion.isConnected && opcion("lampara")?.checked, "el ícono se conserva al redibujar el editor");
      await guardarIcono();
      await until(() => tasks[0].icon === "lampara" && !visible($(".tareas-editor")), "el guardado del ícono");
      await abrir("estado");
      assert(!$("[data-task-id]"), "Estado sigue mostrando la tarea");
      await abrir("control/tareas");
      await until(ejecutar, "Ejecutar una vez");
      await clic(ejecutar());
      await until(deshacer, "Deshacer mientras la tarea corre");
      await clic(deshacer());
      await until(() => !deshacer(), "control restaurado");
      assert(llamados.join() === "tasks/run,auto", "Deshacer no restauró el control: " + llamados);
      await clic(ejecutar());
      await until(deshacer, "segundo arranque");
      output.manual_cmd = {on: false};
      await clic(deshacer());
      await until(() => !deshacer() && llamados.join() === "tasks/run,auto,tasks/run", "el corte alcanzó otra orden: " + llamados);
      await abrir("control/tareas/manual-grid");
      assert(opcion("lampara").checked, "el editor de tarea no releyó el ícono");
      await clic(opcion("").parentElement);
      await guardarIcono();
      await until(() => !Object.hasOwn(tasks[0], "icon") && !visible($(".tareas-editor")), "el guardado de Sin ícono");
      await abrir("estado");
      assert(!$("[data-task-id]"), "quitar el ícono volvió a pintar la tarea en Estado");
    } finally { window.fetch = f0; }
  }));

  await test("atajos cuenta: mm:ss baja cada segundo, llega a cero y sin hora conserva Stop sin inventar restante", () => conAtajos(async (ctx) => {
    ctx.state.shortcut = {...atajosDePrueba()[1], active: true, remaining_s: 754};
    await abrir("estado");
    const cuenta = $(".cuenta-atajo");
    assert(cuenta.textContent === "12:34", "formato: " + cuenta.textContent);
    cuenta.dataset.hasta = String(Date.now() + 73300); pintarCuentas();
    assert(cuenta.textContent === "01:14", "no actualiza con el reloj: " + cuenta.textContent);
    cuenta.dataset.hasta = String(Date.now() - 1000); pintarCuentas();
    assert(cuenta.textContent === "00:00" && botonAtajo("fumigar").getAttribute("aria-pressed") === "true", "la web terminó el atajo por su cuenta");
    ctx.state.shortcut.remaining_s = null; ctx.state.time.valid = false;
    await abrir("estado");
    assert(botonAtajo("fumigar").getAttribute("aria-label") === "Parar Fumigar" && !$(".cuenta-atajo") && /no tiene hora/.test(botonAtajo("fumigar").title), "inventó cuenta sin hora");
    await ordenAtajo(ctx, botonAtajo("fumigar"));
    assert(ctx.posts.at(-1).path === "shortcut/stop", "Stop depende de tener hora");
  }));

  await test("atajos portada: error de arranque o Stop conserva el estado y muestra el error", () => conAtajos(async (ctx) => {
    await abrir("estado"); ctx.errorOrden = "se necesita hora válida";
    await clic(botonAtajo("fumigar"));
    await ordenAtajo(ctx, $('[data-atajo-lanzar="fumigar"]'));
    assert(!ctx.state.shortcut.active && $(".atajo-nombre", botonAtajo("fumigar")).textContent === "Fumigar" && !botonAtajo("fumigar").disabled, "el arranque fallido cambió la selección");
    assert($$(".toast").some((t) => t.textContent === ctx.errorOrden), "ocultó el error de arranque");
    ctx.errorOrden = null; await clic(botonAtajo("fumigar"));
    await ordenAtajo(ctx, $('[data-atajo-lanzar="fumigar"]'));
    ctx.errorOrden = "no se pudo guardar Stop"; await ordenAtajo(ctx, botonAtajo("fumigar"));
    assert(ctx.state.shortcut.active && botonAtajo("fumigar").getAttribute("aria-pressed") === "true" && !botonAtajo("fumigar").disabled, "el Stop fallido pareció confirmado");
    assert($$(".toast").some((t) => t.textContent === ctx.errorOrden), "ocultó el error de Stop");
  }));

  await test("atajos snapshot: el activo quitado de config conserva Stop y la pausa CO₂ usa sus acciones originales", () => conAtajos(async (ctx) => {
    ctx.config = [];
    ctx.state.shortcut = {...atajosDePrueba()[0], active: true, remaining_s: null};
    ctx.state.controllers = [...ctx.state.controllers.filter((c) => c.variable !== "co2"), {id: "gas", variable: "co2", value: 850, target: 1000, active: true, why: "demand"}];
    await abrir("estado");
    assert($$(".atajos > button").length === 1 && botonAtajo("presencia").getAttribute("aria-label") === "Parar Estoy en la sala", "se perdió el Stop del snapshot");
    assert(/Frenado por Estoy en la sala/.test($(".metric.co2").textContent), "la métrica no usa el snapshot");
    ctx.state.shortcut.actions = [{target: "luz", do: "off"}];
    await abrir("estado");
    // Lo que el CO₂ está haciendo («Inyectando») va en su fila de Equipos, no en la métrica. Lo que no debe pasar es la pausa.
    assert(!/Frenado por/.test($(".metric.co2").textContent), "cualquier atajo se presentó como pausa de CO₂: " + $(".metric.co2").textContent);
    assert($$(".salida-sub").some((s) => /inyectando/i.test(s.textContent)), "la fila de Equipos del CO₂ no dice que inyecta");
    await ordenAtajo(ctx, botonAtajo("presencia")); assert(!$(".atajos"), "la fila vacía siguió visible después de Stop");
  }));

  await test("atajos órdenes: una petición en vuelo sigue bloqueada al redibujar y un 503 relee el estado en RAM", () => conAtajos(async (ctx) => {
    await abrir("estado"); ctx.retenerOrden = true;
    botonAtajo("fumigar").click();
    $('[data-atajo-lanzar="fumigar"]').click();
    await until(() => ctx.soltarOrden, "el POST de atajo retenido");
    await abrir("estado");
    assert($$(".atajos > button").every((b) => b.disabled), "un redibujo liberó la orden en vuelo");
    botonAtajo("presencia").click(); assert(ctx.posts.length === 1, "salió otra orden mientras esperaba");
    ctx.soltarOrden();
    await until(() => $$(".atajos > button").every((b) => !b.disabled), "que termine la orden");
    ctx.retenerOrden = false; ctx.errorPersistir = "atajo terminado en RAM; no se pudo persistir";
    await ordenAtajo(ctx, botonAtajo("fumigar"));
    assert(!ctx.state.shortcut.active && $(".atajo-nombre", botonAtajo("fumigar")).textContent === "Fumigar", "503 ocultó el Stop que ya se aplicó en RAM");
    assert($$(".toast").some((t) => t.textContent === ctx.errorPersistir), "ocultó el fallo de persistencia");
    ctx.errorPersistir = "atajo activo en RAM; no se pudo persistir";
    await clic(botonAtajo("fumigar"));
    await ordenAtajo(ctx, $('[data-atajo-lanzar="fumigar"]'));
    assert(ctx.state.shortcut.active && botonAtajo("fumigar").getAttribute("aria-pressed") === "true", "503 ocultó el arranque aplicado en RAM");
  }));

  await test("atajos configurar: menú, hasta cuatro, nombres, minutos y acciones se guardan sin operar salidas", () => conAtajos(async (ctx) => {
    await abrir("atajos");
    assert($('[role="tab"][aria-selected="true"]')?.textContent.trim() === "Atajos" && $('#atajos a[href="#control"][aria-current="page"]'), "falta Control › Atajos");
    await cambiarAtajo($('[data-shortcut-name="fumigar"]'), "Trabajar");
    await cambiarAtajo($('[data-shortcut-minutes="fumigar"]'), 45);
    const form = editorAtajo("fumigar");
    await cambiarAtajo($('[data-shortcut-target="luz"]', form), "level");
    await cambiarAtajo($('[data-shortcut-percent="luz"]', form), 18);
    await cambiarAtajo($('[data-shortcut-target="ventilador"]', form), "on");
    for (let i = 0; i < 2; i++) {
      await clic($("[data-shortcut-add]"));
      const nuevo = $$("[data-shortcut-editor]").at(-1);
      await cambiarAtajo($("[data-shortcut-name]", nuevo), "Nuevo " + i);
      await cambiarAtajo($("[data-shortcut-minutes]", nuevo), 20 + i);
    }
    assert($$("[data-shortcut-editor]").length === 4 && $("[data-shortcut-add]").disabled, "permite más de cuatro");
    await clic($(".barra-guardar button"));
    const guardado = ctx.config.find((a) => a.id === "fumigar");
    assert(guardado.name === "Trabajar" && guardado.minutes === 45 && guardado.actions.some((a) => a.target === "luz" && a.do === "level" && a.percent === 18)
      && guardado.actions.some((a) => a.target === "ventilador" && a.do === "on"), "contrato guardado: " + JSON.stringify(guardado));
    assert(ctx.config.slice(-2).every((a, i) => a.name === "Nuevo " + i && a.minutes === 20 + i), "no guardó los dos atajos nuevos");
    assert(ctx.posts.length === 1 && ctx.posts[0].path === "shortcuts" && $(".barra-guardar").hidden, "guardar operó equipos o no limpió cambios");
    const quitar = $$("button", $$("[data-shortcut-editor]").at(-1)).find((b) => b.textContent === "Quitar atajo");
    await clic(quitar); await clic(quitar);  // pide un segundo toque, como Quitar regla
    assert($$("[data-shortcut-editor]").length === 3 && !$("[data-shortcut-add]").disabled && !$(".barra-guardar").hidden, "quitar no habilita alta ni marca cambios");
  }));

  await test("atajos acciones: todos los destinos, cada uno una vez; CO₂/riego nunca on y nivel sólo en luz", () => conAtajos(async () => {
    await abrir("atajos"); const form = editorAtajo("fumigar");
    const opciones = (target) => $$("option", $('[data-shortcut-target="' + target + '"]', form)).map((o) => o.value);
    assert(!opciones("co2").includes("on") && opciones("luz").includes("on"), "CO₂ ofrece encender, o la luz regulable no ofrece prender al X %");
    assert(opciones("luz").includes("level") && opciones("ventilador").includes("on") && !opciones("ventilador").includes("level"), "acciones fuera de su destino");
    const destino = $('[data-shortcut-action="co2"] select', form), valores = $$("option", destino).map((o) => o.value);
    assert([...valores].sort().join() === Object.keys(DESTINOS_ATAJOS).sort().join() && !valores.includes("aire"), "destinos ofrecidos: " + valores);
    assert($$("option", destino).filter((o) => o.disabled).map((o) => o.value).sort().join() === "extractor,luz,ventilador", "deja repetir un destino de otra acción");
    const agregar = $('[data-shortcut-action-add="fumigar"]', form);
    await clic(agregar);
    await cambiarAtajo($("select", $$(".atajo-accion", form).at(-1)), "riego");
    assert(opciones("riego").filter(Boolean).join() === "off", "riego ofrece una acción distinta de apagar");
    await cambiarAtajo($('[data-shortcut-target="riego"]', form), "off");
    for (let i = 0; i < 3; i++) {
      await clic(agregar);
      const salida = $("select", $$(".atajo-accion", form).at(-1));
      const libre = [...salida.options].find((o) => o.value && !o.disabled);
      assert(libre, "no se ofrece el destino libre " + (i + 1));
      await cambiarAtajo(salida, libre.value);
    }
    assert($$(".atajo-accion", form).length === 8 && agregar.disabled, "permite más de ocho acciones o repetir destino");
  }));

  await test("atajos sin equipos: no ofrece destinos ni deja agregar acción; los de fábrica se quitan y guardan con los botones juntos", () => conAtajos(async (ctx) => {
    await abrir("atajos"); const form = editorAtajo("presencia");
    assert($('[data-shortcut-action-add="presencia"]', form).disabled, "sin equipos se puede agregar una acción");
    const opciones = $('[data-shortcut-action="co2"] select', form);
    assert(!$('option[value="extractor"]', opciones) && !$('option[value="riego"]', opciones), "sin equipos ofrece destinos");
    const quitarFumigar = $$("button", editorAtajo("fumigar")).filter((b) => b.textContent === "Quitar acción");
    assert(quitarFumigar.length === 4 && new Set(quitarFumigar.map((b) => b.className + "|" + b.parentElement.className)).size === 1, "los Quitar acción no son todos iguales");
    await clic(quitarFumigar[0]);
    await clic(quitarFumigar[0]);
    const segundo = $$("button", editorAtajo("fumigar")).find((b) => b.textContent === "Quitar acción");
    await clic(segundo);
    await clic(segundo);
    const botones = $(".atajo-botones", form);
    assert(botones && $$("button", botones).map((b) => b.textContent).join() === "Agregar acción,Quitar atajo", "Agregar acción no está al lado de Quitar atajo");
    await clic($(".barra-guardar button"));
    const presencia = ctx.config.find((a) => a.id === "presencia"), fumigar = ctx.config.find((a) => a.id === "fumigar");
    assert(JSON.stringify(presencia.actions) === JSON.stringify([{target: "co2", do: "off"}]), "presencia: " + JSON.stringify(presencia.actions));
    assert(fumigar.actions.map((a) => a.target).join() === "ventilador,luz", "fumigar: " + JSON.stringify(fumigar.actions));
  }, {devices: []}));

  await test("atajos extractor enlazado: se ofrece sin aviso, se agrega con apagar y prender, y se guarda", () => conAtajos(async (ctx) => {
    await abrir("atajos"); const form = editorAtajo("presencia"), agregar = $('[data-shortcut-action-add="presencia"]', form);
    assert(agregar && !agregar.disabled, "con extractor enlazado no se puede agregar una acción");
    await clic(agregar);
    const nueva = $$(".atajo-accion", form).at(-1), select = $("select", nueva);
    await cambiarAtajo(select, "extractor");
    assert(nueva.dataset.shortcutAction === "extractor" && select.value === "extractor" && select.selectedOptions[0].parentElement.label !== "Sin salidas todavía"
      && !$(".atajo-aviso:not([hidden])", nueva), "el extractor enlazado no se ofrece limpio");
    const accion = $('[data-shortcut-target="extractor"]', form);
    assert([...accion.options].map((o) => o.value).filter(Boolean).join() === "off,on", "el extractor no ofrece apagar y prender");
    await cambiarAtajo(accion, "on");
    await clic($(".barra-guardar button"));
    const presencia = ctx.config.find((a) => a.id === "presencia");
    assert(JSON.stringify(presencia.actions) === JSON.stringify([{target: "co2", do: "off"}, {target: "extractor", do: "on"}]), "presencia: " + JSON.stringify(presencia.actions));
  }, {devices: [{id: "sala", links: [{key: "sala/extraccion", role: "extractor", entity: "switch/Aire"}]}]}));

  await test("atajos destinos: reconoce CO₂ por controlador o clave y ofrece sólo destinos con salidas", async () => {
    for (const [links, controllers, hayCo2, hayRiego, hayExtractor] of [
      [[{key: "sala/gas", role: "gas", entity: "switch/Gas"}], [{variable: "co2", outputs: [{role: "gas", direction: "raises"}]}], true, false, false],
      [[{key: "sala/co2", role: "", entity: "switch/Gas"}], [], true, false, false],
      [[{key: "sala/extraccion", role: "extractor", entity: "switch/Aire"}, {key: "sala/quinta", role: "zona5", entity: "switch/Zona"}],
        [{variable: "co2", outputs: [{role: "extractor", direction: "lowers"}]}], false, true, true]
    ]) await conAtajos(async () => {
      await abrir("atajos");
      const opciones = $('[data-shortcut-action="co2"] select', editorAtajo("presencia")), opcion = (k) => $('option[value="' + k + '"]', opciones);
      const sinSalida = (k) => opcion(k)?.parentElement.label === "Sin salidas todavía";
      assert(sinSalida("co2") === !hayCo2, "CO₂ guardado: sin salida mal marcado");
      assert(!!opcion("riego") === hayRiego && !sinSalida("riego"), "riego ofrecido mal");
      assert(!!opcion("extractor") === hayExtractor, "extractor ofrecido mal");
      assert(!opcion("luz"), "luz sin salidas se ofrece");
      assert($('[data-shortcut-action="ventilador"] .atajo-aviso:not([hidden])', editorAtajo("fumigar")), "la acción guardada cuyo destino no está no avisa");
    }, {devices: [{id: "sala", links}], controllers});
  });

  await test("atajos relé y dimmer: el nivel sólo se ofrece con luz regulable", async () => {
    for (const [opciones, regulable] of [[{brillo: false}, false], [{}, true]]) await conAtajos(async () => {
      await abrir("atajos"); const form = editorAtajo("fumigar"), luz = $('[data-shortcut-target="luz"]', form);
      assert(!!$('option[value="level"]', luz) === regulable, regulable ? "el dimmer no ofrece nivel" : "el relé ofrece nivel");
      if (!regulable) return;
      await cambiarAtajo(luz, "level");
      assert(!$('[data-shortcut-inactive="luz"]', form), "el dimmer con nivel avisa que no hace nada");
    }, opciones);
  });

  await test("atajos slider: sincroniza porcentaje, valida y guarda el número", () => conAtajos(async (ctx) => {
    await abrir("atajos"); const form = editorAtajo("fumigar");
    await cambiarAtajo($('[data-shortcut-target="luz"]', form), "level");
    const numero = $('[data-shortcut-percent="luz"]', form), slider = $('input[type="range"]', numero.closest(".atajo-nivel"));
    assert(slider && slider.disabled && numero.value === "", "el slider usa un porcentaje sin elegir");
    await escribir(numero, 30);
    assert(!slider.disabled && slider.value === "30", "el slider no habilita el porcentaje elegido");
    await escribir(slider, 67);
    assert(numero.value === "67" && !$(".barra-guardar").hidden, "slider no cambia porcentaje ni vigilar");
    await escribir(numero, 25); assert(slider.value === "25", "número no cambia slider");
    await escribir(numero, 25.5);
    assert(numero.getAttribute("aria-invalid") === "true" && slider.value === "25", "decimal mueve slider o pasa validación");
    await escribir(slider, 68);
    await clic($(".barra-guardar button"));
    assert(ctx.config.find((a) => a.id === "fumigar").actions.find((a) => a.target === "luz").percent === 68, "no guardó porcentaje del slider");
  }));

  await test("atajos nivel sin luz regulable: avisa que no hace nada y guardar conserva la acción", async () => {
    const shortcuts = [{id: "nivel", name: "Nivel", minutes: 15, actions: [{target: "luz", do: "level", percent: 18}]}];
    for (const opciones of [{brillo: false}, {devices: [{id: "solo", links: [{key: "solo/aire", role: "extractor", entity: "switch/Aire"}]}]}]) {
      await conAtajos(async (ctx) => {
        await abrir("atajos"); const form = editorAtajo("nivel"), luz = $('[data-shortcut-target="luz"]', form);
        assert(luz && luz.value === "level" && $('[data-shortcut-action="luz"] .atajo-aviso:not([hidden])', form), "el nivel guardado no avisa que no hace nada");
        const numero = $('[data-shortcut-percent="luz"]', form), slider = $('input[type="range"]', numero.closest(".atajo-nivel"));
        assert(numero.disabled && slider && slider.disabled, "sin dimmer deja editar el nivel");
        assert(luz.getAttribute("aria-invalid") !== "true", "un nivel sin brillo invalida la config");
        await cambiarAtajo($('[data-shortcut-name="nivel"]'), "Nivel revisado");
        assert(!$(".barra-guardar button").disabled, "el nivel inactivo bloquea guardar");
        await clic($(".barra-guardar button"));
        assert(JSON.stringify(ctx.config[0].actions) === JSON.stringify(shortcuts[0].actions), "guardar perdio el nivel inactivo");
      }, {...opciones, shortcuts});
    }
  });

  await test("atajos validación: nombre, minutos enteros 1–1440 y porcentaje entero 1–100 bloquean guardar", () => conAtajos(async () => {
    await abrir("atajos"); const form = editorAtajo("fumigar"), nombre = $('[data-shortcut-name]', form), minutos = $('[data-shortcut-minutes]', form);
    const guardar = () => $(".barra-guardar button");
    await cambiarAtajo(nombre, ""); assert(guardar().disabled && nombre.getAttribute("aria-invalid") === "true", "acepta nombre vacío");
    await cambiarAtajo(nombre, "Prueba");
    for (const valor of ["", 0, 1441, 1.5]) { await cambiarAtajo(minutos, valor); assert(guardar().disabled && minutos.getAttribute("aria-invalid") === "true", "acepta minutos " + valor); }
    await cambiarAtajo(minutos, 1440); assert(!guardar().disabled, "rechaza 1440 minutos");
    await cambiarAtajo($('[data-shortcut-target="luz"]', form), "level");
    const percent = $('[data-shortcut-percent="luz"]', form);
    for (const valor of ["", 0, 101, 2.5]) { await cambiarAtajo(percent, valor); assert(guardar().disabled && percent.getAttribute("aria-invalid") === "true", "acepta porcentaje " + valor); }
    await cambiarAtajo(percent, 100); assert(!guardar().disabled, "rechaza 100 %");
    await cambiarAtajo($('[data-shortcut-target="luz"]', form), "off");
    assert(percent.disabled && percent.closest("[hidden]"), "el porcentaje participa al apagar");
  }));

  await test("atajos guardar: error conserva borrador y pendiente; editar config no cambia el snapshot activo", () => conAtajos(async (ctx) => {
    ctx.state.shortcut = {...atajosDePrueba()[1], active: true, remaining_s: 1200};
    await abrir("atajos"); const nombre = $('[data-shortcut-name="fumigar"]');
    await cambiarAtajo(nombre, "Cambió la receta"); ctx.errorGuardar = "disco sin escritura";
    await clic($(".barra-guardar button"));
    assert(nombre.isConnected && nombre.value === "Cambió la receta" && !$(".barra-guardar").hidden && $$(".toast").some((t) => t.textContent === ctx.errorGuardar), "perdió el borrador o escondió el error");
    ctx.errorGuardar = null; await clic($(".barra-guardar button"));
    assert(ctx.config.find((a) => a.id === "fumigar").name === "Cambió la receta" && ctx.state.shortcut.name === "Fumigar", "editar alteró el snapshot");
    assert(ctx.posts.every((p) => p.path === "shortcuts"), "editar disparó un atajo");
  }));

  await test("atajos destino sin salida: guardar lo acepta y conserva la acción; activar muestra que no hay salida y no arranca", () => conAtajos(async (ctx) => {
    await abrir("atajos"); const form = editorAtajo("ventila"), nombre = $('[data-shortcut-name="ventila"]', form);
    assert($('[data-shortcut-action="extractor"] .atajo-aviso:not([hidden])', form), "el destino sin salida no avisa");
    await cambiarAtajo(nombre, "Ventila revisada");
    await clic($(".barra-guardar button"));
    assert(ctx.config[0].name === "Ventila revisada" && JSON.stringify(ctx.config[0].actions) === JSON.stringify([{target: "extractor", do: "off"}]), "guardar no conservó la acción sin salida");
    await abrir("estado");
    const antes = ctx.posts.length;
    await clic(botonAtajo("ventila"));
    const alcance = $("[data-atajo-alcance]");
    assert(alcance && !alcance.hidden && /Extractor/.test($("[data-alcance-sin]", alcance)?.textContent || "") && !$("[data-atajo-lanzar]", alcance), "no explicó que no hay salida: " + alcance?.textContent);
    assert(ctx.posts.length === antes && !ctx.state.shortcut.active, "el atajo sin salidas arrancó igual");
  }, {devices: [{id: "atajo", links: [{key: "atajo/luz", role: "luz", entity: "switch/Luz"}]}], shortcuts: [{id: "ventila", name: "Ventila", minutes: 10, actions: [{target: "extractor", do: "off"}]}]}));

  await test("atajos activo: guardar edita la lista sin tocar el activo y lo dice; Stop lo libera y el siguiente arranque usa lo guardado", () => conAtajos(async (ctx) => {
    const formulario = () => editorAtajo("fumigar");
    await abrir("atajos");
    await cambiarAtajo($('[data-shortcut-name="fumigar"]', formulario()), "Fumigar bis");
    await clic($(".barra-guardar button"));
    assert(!$$(".toast").some((t) => /sigue con sus acciones/.test(t.textContent)), "avisó del activo aunque no cambió ninguna acción");
    const quitarUna = async () => { const qb = $$("button", formulario()).find((b) => b.textContent === "Quitar acción"); await clic(qb); await clic(qb); };
    await quitarUna();
    await quitarUna();
    await clic($(".barra-guardar button"));
    assert($$(".toast").some((t) => /sigue con sus acciones anteriores/.test(t.textContent)), "no avisó que el activo sigue con sus acciones");
    assert(ctx.state.shortcut.name === "Fumigar" && ctx.state.shortcut.actions.length === 4 && ctx.config.find((a) => a.id === "fumigar").actions.length === 2, "editar alteró el activo o no guardó");
    assert(ctx.posts.every((p) => p.path === "shortcuts"), "editar disparó un atajo");
    await abrir("estado");
    await ordenAtajo(ctx, botonAtajo("fumigar"));
    assert(ctx.posts.at(-1).path === "shortcut/stop" && !ctx.state.shortcut.active, "Stop no liberó el activo");
    await clic(botonAtajo("fumigar"));
    await ordenAtajo(ctx, $('[data-atajo-lanzar="fumigar"]'));
    assert(ctx.posts.at(-1).path === "shortcut" && ctx.state.shortcut.actions.length === 2, "el siguiente arranque no usó lo guardado");
  }, {activo: {...atajosDePrueba()[1], active: true, remaining_s: 1200}}));

  await test("portada: prioriza Salidas y Avisos, luego Notas y accesos; migra los órdenes de fábrica anteriores", () => {
    // Aire no es tarjeta de portada; el orden de fábrica empieza en Mediciones.
    assert(IDS_PORTADA.join() === "mediciones,fase,objetivo,salidas,atajos,avisos,riego,sensores,notas,pendientes",
      "orden de fábrica: " + IDS_PORTADA);
    for (const anterior of ORDENES_PORTADA_ANTERIORES)
      assert(normalizarPortada({orden: anterior.split(",")}).orden.join() === IDS_PORTADA.join(), "no actualiza el orden de fábrica anterior " + anterior);
    const propio = normalizarPortada({orden: ["atajos", "salidas"]});
    assert(propio.orden[0] === "atajos" && propio.orden[1] === "salidas", "pisa un orden elegido: " + propio.orden);
  });

  await test("portada: una tarjeta que no estaba en el orden guardado entra visible; las ocultas siguen ocultas", () => {
    const viejo = IDS_PORTADA.filter((id) => id !== "avisos");
    const pref = normalizarPortada({visibles: viejo.filter((id) => id !== "sensores"), orden: viejo});
    assert(pref.visibles.includes("avisos"), "la tarjeta nueva quedó oculta: " + pref.visibles);
    assert(!pref.visibles.includes("sensores"), "mostró una tarjeta ocultada: " + pref.visibles);
  });

  await test("atajos portada: migra selección y orden locales de presencia sin agregar una segunda tarjeta", () => {
    const resto = IDS_PORTADA.filter((id) => id !== "fase" && id !== "atajos");
    const pref = normalizarPortada({visibles: ["presencia", "fase"], orden: ["fase", "presencia", "atajos", ...resto]});
    assert(pref.visibles.join() === "atajos,fase" && pref.orden[0] === "fase" && pref.orden[1] === "atajos"
      && pref.orden.filter((id) => id === "atajos").length === 1 && !pref.orden.includes("presencia"), "migración: " + JSON.stringify(pref));
  });

  await test("tareas guardadas: guardar no manda órdenes y el override ejecuta una vez sin cambiar el guardado", async () => {
    const fx = JSON.parse(JSON.stringify(await get("state")));
    const output = fx.outputs.find((o) => o.key === "potencia/aire") || fx.outputs.find((o) => !o.climate);
    assert(output, "el fixture no publica una salida binaria para el manual");
    const f0 = window.fetch, tasks = [], saves = [], orders = [];
    window.fetch = (u, o = {}) => {
      const url = String(u);
      if (url.endsWith("/cp/api/state")) return Promise.resolve(new Response(JSON.stringify(fx)));
      if (url.endsWith("/cp/api/tasks")) {
        if (o.method === "POST") {
          const next = JSON.parse(o.body).tasks; saves.push(next); tasks.splice(0, tasks.length, ...next);
          return Promise.resolve(new Response(JSON.stringify({ok: true, tasks})));
        }
        return Promise.resolve(new Response(JSON.stringify({tasks})));
      }
      if (["/cp/api/manual", "/cp/api/irrigate", "/cp/api/tasks/run"].some((path) => url.endsWith(path)) && o.method === "POST") {
        orders.push({url, body: JSON.parse(o.body)});
        return Promise.resolve(new Response('{"ok":true}'));
      }
      return f0(u, o);
    };
    const set = (key, value) => {
      const el = [...$$("#app [data-draft]")].find((x) => x.dataset.draft === key);
      assert(el, "no aparece el campo " + key); el.value = String(value);
      el.dispatchEvent(new Event("input", {bubbles: true})); el.dispatchEvent(new Event("change", {bubbles: true}));
      return el;
    };
    try {
      await abrir("control/tareas");
      await until(() => $("[data-saved-tasks]"), "la tarjeta de tareas");
      await nuevaTarea();
      set("tarea:nueva:nombre", "Ventilar");
      set("tarea:nueva:minutos", 30);
      set("tarea:nueva:salida", output.key);
      await until(() => [...$$("#app [data-draft]")].find((x) => x.dataset.draft === "tarea:nueva:salida")?.value === output.key, "que se actualice la salida elegida");
      await clic($$("button", $("[data-saved-tasks]")).find((b) => b.textContent === "Guardar tarea"));
      await until(() => saves.length === 1, "que guarde la tarea");
      assert(orders.length === 0, "guardar mandó una orden manual/riego");
      assert(tasks.length === 1 && tasks[0].body.minutes === 30, "no guardó la duración original");
      const row = await until(() => $(".task-row"), "la fila guardada");
      set("tarea-run:" + tasks[0].id, 7);
      await clic($$("button", row).find((b) => b.textContent === "Ejecutar una vez"));
      await until(() => orders.length === 1, "una orden de ejecución");
      assert(orders[0].url.endsWith("/cp/api/tasks/run") && orders[0].body.task.body.output === output.key
        && orders[0].body.task.body.minutes === 30 && orders[0].body.minutes === 7,
        "la ejecución no envió la tarea mostrada y el override separado: " + JSON.stringify(orders[0]));
      assert(saves.length === 1 && tasks[0].body.minutes === 30, "el override mutó o volvió a guardar la tarea");
    } finally { window.fetch = f0; }
  });

  await test("tareas guardadas: Regar zona guarda path irrigate sin mandar orden y Ejecutar una vez pide el riego guardado", async () => {
    const fx = JSON.parse(JSON.stringify(await get("state")));
    const f0 = window.fetch, tasks = [], saves = [], orders = [];
    window.fetch = (u, o = {}) => {
      const url = String(u);
      if (url.endsWith("/cp/api/state")) return Promise.resolve(new Response(JSON.stringify(fx)));
      if (url.endsWith("/cp/api/tasks")) {
        if (o.method === "POST") {
          const next = JSON.parse(o.body).tasks; saves.push(next); tasks.splice(0, tasks.length, ...next);
          return Promise.resolve(new Response(JSON.stringify({ok: true, tasks})));
        }
        return Promise.resolve(new Response(JSON.stringify({tasks})));
      }
      if (["/cp/api/manual", "/cp/api/irrigate", "/cp/api/tasks/run"].some((path) => url.endsWith(path)) && o.method === "POST") {
        orders.push({url, body: JSON.parse(o.body)});
        return Promise.resolve(new Response('{"ok":true}'));
      }
      return f0(u, o);
    };
    const set = (key, value) => {
      const el = [...$$("#app [data-draft]")].find((x) => x.dataset.draft === key);
      assert(el, "no aparece el campo " + key); el.value = String(value);
      el.dispatchEvent(new Event("input", {bubbles: true})); el.dispatchEvent(new Event("change", {bubbles: true}));
      return el;
    };
    try {
      await abrir("control/tareas");
      await until(() => $("[data-saved-tasks]"), "la tarjeta de tareas");
      await nuevaTarea();
      set("tarea:nueva:nombre", "Regar 1");
      set("tarea:nueva:tipo", "riego");
      await until(() => [...$$("#app [data-draft]")].find((x) => x.dataset.draft === "tarea:nueva:zona"), "que aparezca el campo de zona");
      set("tarea:nueva:zona", 1);
      set("tarea:nueva:medida", "seconds");
      set("tarea:nueva:cantidad", 30);
      await clic($$("button", $("[data-saved-tasks]")).find((b) => b.textContent === "Guardar tarea"));
      await until(() => saves.length === 1, "que guarde la tarea de riego");
      assert(orders.length === 0, "guardar mandó una orden de riego");
      assert(tasks.length === 1 && tasks[0].path === "irrigate" && tasks[0].body.zone === 1 && tasks[0].body.seconds === 30 && tasks[0].body.ml === undefined,
        "la tarea de riego no se guardó con el body esperado: " + JSON.stringify(tasks));
      const row = await until(() => $(".task-row"), "la fila de riego");
      assert(!row.querySelector('[data-draft^="tarea-run:"]'), "la tarea de riego muestra override de minutos");
      await clic($$("button", row).find((b) => b.textContent === "Ejecutar una vez"));
      await until(() => orders.length === 1, "una orden de riego");
      const pedido = orders[0].body;
      assert(orders[0].url.endsWith("/cp/api/tasks/run") && JSON.stringify(pedido.task) === JSON.stringify(tasks[0]) && Object.keys(pedido).length === 1,
        "el pedido no llevó sólo la tarea guardada: " + JSON.stringify(orders[0]));
      assert(saves.length === 1, "ejecutar volvió a guardar la tarea");
    } finally {
      window.fetch = f0;
      for (const k of Object.keys(drafts)) if (k.startsWith("tarea:nueva:")) delete drafts[k];
      $$(".toast").forEach((t) => t.remove());
    }
  });

  await test("tareas guardadas: clic derecho en Estado abre el editor de la tarea en Control", async () => {
    const fx = JSON.parse(JSON.stringify(await get("state")));
    const output = fx.outputs.find((o) => o.key === "potencia/aire") || fx.outputs.find((o) => !o.climate);
    assert(output, "el fixture no publica una salida binaria para la tarea");
    const f0 = window.fetch, tasks = [{id: "t9", name: "Ventilar", path: "manual", body: {output: output.key, on: true, minutes: 10}}];
    window.fetch = (u, o = {}) => {
      const url = String(u);
      if (url.endsWith("/cp/api/state")) return Promise.resolve(new Response(JSON.stringify(fx)));
      if (url.endsWith("/cp/api/tasks") && !o.method) return Promise.resolve(new Response(JSON.stringify({tasks})));
      return f0(u, o);
    };
    try {
      await abrir("control/tareas");
      await until(() => $('[data-saved-tasks] [data-task-id="t9"]'), "la lista de tareas en Control › Tareas");
      assert($$("[data-saved-tasks] button").some((b) => b.textContent === "Nueva tarea"), "Control › Tareas no ofrece Nueva tarea");
      await clic($$('[data-task-id="t9"] button').find((b) => b.textContent === "Editar"));
      await until(() => visible($(".tareas-editor")) && $(".tareas-editor h3").textContent === "Editar tarea", "el editor de la tarea en Control › Tareas");
      await abrir("estado");
      assert(!$('[data-task-id="t9"]'), "Estado sigue mostrando la tarea");
      await abrir("control/tareas/t9");
      await until(() => visible($(".tareas-editor")) && location.hash === "#control/tareas/t9", "el editor de la tarea no abre desde Control › Tareas");
    } finally { window.fetch = f0; await abrir("estado"); }
  });

  await test("tareas guardadas: sin tareas no hay tarjeta en Estado y Nueva tarea sigue en Control", async () => {
    const f0 = window.fetch;
    window.fetch = (u, o = {}) => {
      if (!o.method && String(u).endsWith("/cp/api/tasks")) return Promise.resolve(new Response('{"tasks":[]}'));
      if (!o.method && String(u).endsWith("/cp/api/shortcuts")) return Promise.resolve(new Response('{"shortcuts":[]}'));
      return f0(u, o);
    };
    try {
      await abrir("estado");
      assert(!tarjeta("Atajos"), "la portada muestra una tarjeta vacía");
      await abrir("control/tareas");
      assert($$("[data-saved-tasks] button").some((b) => b.textContent === "Nueva tarea"), "Control no ofrece crear tareas");
    } finally { window.fetch = f0; await abrir("estado"); }
  });

  await test("diseño Estado: riego en portada sin controles, tareas abren con Nueva/Editar", async () => {
    const f0 = window.fetch;
    const tasks = [{id: "diseno", name: "Ventilar", path: "manual", body: {output: "diseno/deshumidificador", on: true, minutes: 10}}];
    window.fetch = (u, opts) => String(u).endsWith("/cp/api/tasks") ? Promise.resolve(new Response(JSON.stringify({tasks}))) : f0(u, opts);
    riegoAbierto = false; tareaEditorAbierto = false; editarTareaId = null;
    try {
      await conSalidasDiseno([salidaDiseno("diseno/bomba"), salidaDiseno("diseno/deshumidificador")],
        [{key: "diseno/bomba", role: "bomba"}, {key: "diseno/deshumidificador", role: "deshumidificador"}], async () => {
        const riego = tarjeta("Riego");
        assert(riego && !$$("input, select, button", riego).length, "la tarjeta Riego de la portada tiene controles");
        assert(!$("[data-task-id]"), "Estado muestra la tarea");
        await abrir("control/tareas");
        assert(!visible($(".tareas-editor")) && visible($("[data-task-id]")) && $$("button", $("[data-task-id]")).some((b) => b.textContent === "Ejecutar una vez"), "Control › Tareas no ofrece ejecutar");
        assert(!$$(":scope > p", tarjeta("Atajos")).some((p) => /Se guardan en el master/.test(p.textContent)), "Tareas conserva la introducción genérica");
        await abrir("control/tareas");
        await until(() => $("[data-saved-tasks]"), "la tarjeta de tareas en Control");
        await nuevaTarea(); assert(visible($(".tareas-editor")) && $(".tareas-editor h3").textContent === "Nueva tarea", "Nueva tarea no abre el editor");
        await clic($$(".tareas-editor button").find((b) => b.textContent === "Cancelar"));
        await until(() => !visible($(".tareas-editor")), "cerrar editor");
        await clic($$(".task-row button").find((b) => b.textContent === "Editar"));
        await until(() => visible($(".tareas-editor")) && $(".tareas-editor h3").textContent === "Editar tarea", "editor de la tarea");
      });
    } finally {
      window.fetch = f0; tareaEditorAbierto = false; editarTareaId = null; riegoAbierto = false;
      for (const k of Object.keys(drafts)) if (k.startsWith("tarea:nueva:")) delete drafts[k];
      $$(".toast").forEach((t) => t.remove());
    }
  });

  await test("tasks: GET reconcilia respuesta perdida y conserva borradores si falla", async () => {
    const fx = JSON.parse(JSON.stringify(await get("state")));
    // 334b4c3 rechaza un CO₂ de más de 5 min antes del POST. potencia/co2 es la segunda
    // salida binaria de la sala: con 30 min el guardado no llega a reconciliar.
    const roles = new Map((await get("devices")).devices.flatMap((d) => (d.links || []).map((l) => [l.key, l.role])));
    const esCo2 = (key) => ["co2", "co2_valvula"].includes(roles.get(key)) || /\/co2$/.test(key);
    const salidas = fx.outputs.filter((o) => !o.climate && !esCo2(o.key)).map((o) => o.key);
    assert(salidas.length >= 3, "el fixture no tiene 3 salidas binarias que admitan 30 min");
    let tasks = [{id: "otra", name: "Otra", path: "manual", body: {output: salidas[0], on: true, minutes: 10}}];
    const f0 = window.fetch;
    let posts = 0, gets = 0, ordenes = 0, persistir = true, fallarGet = false;
    window.fetch = (u, o = {}) => {
      const url = String(u);
      if (url.endsWith("/cp/api/state")) return Promise.resolve(new Response(JSON.stringify(fx)));
      if (url.endsWith("/cp/api/tasks")) {
        if (o.method === "POST") {
          posts++;
          if (persistir) tasks.splice(0, tasks.length, ...JSON.parse(o.body).tasks.map(t => ({body: t.body, path: t.path, name: t.name, id: t.id})));
          return Promise.reject(new TypeError("respuesta perdida"));
        }
        gets++;
        if (fallarGet && gets === 5)
          return Promise.resolve(new Response('{"error":"sin lectura"}', {status: 503}));
        return Promise.resolve(new Response(JSON.stringify({tasks})));
      }
      if (["/cp/api/manual", "/cp/api/irrigate", "/cp/api/tasks/run"].some((p) => url.endsWith(p)) && o.method === "POST") {
        ordenes++;
        return Promise.resolve(new Response('{"ok":true}'));
      }
      return f0(u, o);
    };
    const set = (key, value) => {
      const el = [...$$("#app [data-draft]")].find((x) => x.dataset.draft === key);
      assert(el, "falta el borrador " + key);
      el.value = String(value);
      el.dispatchEvent(new Event("input", {bubbles: true}));
      el.dispatchEvent(new Event("change", {bubbles: true}));
      return el;
    };
    const read = (key) => [...$$("#app [data-draft]")].find((x) => x.dataset.draft === key)?.value;
    // Cambiar la salida re-renderiza la tarjeta (draw es async): se espera el Guardar nuevo, como haría el usuario.
    const cambiarSalida = async (valor) => {
      const viejo = $$("button", $("[data-saved-tasks]")).find((b) => b.textContent === "Guardar tarea");
      set("tarea:nueva:salida", valor);
      const nuevo = await until(() => { const b = $$("button", $("[data-saved-tasks]")).find((x) => x.textContent === "Guardar tarea"); return b && b !== viejo ? b : null; }, "el Guardar tarea re-renderizado tras cambiar la salida");
      await clic(nuevo);
    };
    try {
      await abrir("control/tareas");
      await until(() => $(".task-row"), "la tarea previa");
      set("tarea-run:otra", 12);
      await nuevaTarea();
      await until(() => read("tarea:nueva:salida") !== undefined, "el campo de salida");
      set("tarea:nueva:nombre", "Primera");
      set("tarea:nueva:minutos", 30);
      await cambiarSalida(salidas[1]);
      await until(() => $$(".task-row").length === 2, "la lista reconciliada");
      assert(posts === 1 && gets === 3, "debía releer, hacer un POST y reconciliar con un GET, sin reintentar");
      assert(tasks[1].body.output === salidas[1] && read("tarea-run:otra") === "12", "perdió el estado o un borrador ajeno");
      assert(ordenes === 0, "guardar envió una orden");

      persistir = false; fallarGet = true;
      await nuevaTarea();
      await until(() => read("tarea:nueva:salida") !== undefined, "el campo de salida");
      set("tarea:nueva:nombre", "Conservar");
      set("tarea:nueva:minutos", 22);
      await cambiarSalida(salidas[2]);
      const banner = await until(() => $("[data-saved-tasks] [role=status]"), "el banner del GET fallido");
      assert(posts === 2 && gets === 5, "el GET fallido causó otro POST");
      fallarGet = false;
      await clic($("button", banner));
      await until(() => read("tarea:nueva:nombre") === "Conservar", "el borrador tras reintentar GET");
      assert(read("tarea:nueva:minutos") === "22" && read("tarea-run:otra") === "12", "perdió otros borradores");
      assert(posts === 2 && ordenes === 0, "reintentar GET envió una petición de escritura");
    } finally { window.fetch = f0; }
  });

  // ---- H4 atajos y tareas: la línea «toca:» en cada ítem ----
  await test("atajos: el editor dice qué salidas toca el atajo", async () => {
    const atajo = {id: "h4toca", name: "", minutes: 15, actions: [{target: "deshumidificador", do: "off"}]};
    await conGets({shortcuts: {shortcuts: [atajo]}}, async () => {
      await abrir("atajos");
      const card = $('[data-shortcut-editor="h4toca"]');
      const toca = card && $(".atajo-toca", card);
      assert(toca && toca.textContent === "toca: Deshumidificador", "línea «toca:» del atajo: " + (toca && toca.textContent));
    });
  });

  await test("tareas: cada tarea guardada dice qué salida o zona toca", async () => {
    const tareas = [{id: "h4man", name: "Deshumidificador 10 min", path: "manual", body: {output: "potencia/deshumidificador", on: true, minutes: 10}},
      {id: "h4riego", name: "Riego zona 2", path: "irrigate", body: {zone: 2, seconds: 30}}];
    await conGets({tasks: {tasks: tareas}}, async () => {
      await abrir("control/tareas");
      const resumen = (id) => { const el = $(`[data-task-id="${id}"] .mute`); return el ? el.textContent : null; };
      assert(resumen("h4man") !== null && resumen("h4man").startsWith("Manual · Deshumidificador · "), "tarea manual: " + resumen("h4man"));
      assert(resumen("h4riego") === "Regar zona 2 · 30 s", "tarea de riego: " + resumen("h4riego"));
    });
  });

  await test("tareas: una fila nula del master deja un error recuperable en Estado", async () => {
    await conAtajos(() => conGets({tasks: {tasks: [null]}}, async () => {
      await abrir("control/tareas");
      const error = await until(() => $("[data-saved-tasks] [role=status]"), "el error de lista en Tareas");
      assert(error.textContent.includes("No se pudo cargar la lista de tareas del master:"), "mensaje de lista inválida: " + error.textContent);
      await abrir("estado");
      assert(!$("[data-task-id]") && botonAtajo("presencia"), "Estado dibujó la tarea nula o perdió el atajo");
    }));
  });
  // ---- H6 atajos y tareas: el nombre de la salida es el de Ambiente; un atajo que comparte salida con Ambiente no avisa ----
  await test("tareas: la salida de una tarea se nombra como Ambiente (por su rol)", async () => {
    const {devices} = await get("devices");
    const conRol = devices.map((d) => ({...d, links: (d.links || []).map((l) => l.key === "potencia/deshumidificador" ? {...l, role: "extractor"} : l)}));
    const tareas = [{id: "h6man", name: "Extractor 10 min", path: "manual", body: {output: "potencia/deshumidificador", on: true, minutes: 10}}];
    await conGets({devices: {devices: conRol}, tasks: {tasks: tareas}}, async () => {
      await abrir("control/tareas");
      const el = $('[data-task-id="h6man"] .mute');
      assert(el && el.textContent.startsWith("Manual · Extractor · "), "tarea manual: " + (el && el.textContent));
    });
  });

  await test("atajos: un atajo que comparte salida con Ambiente no muestra aviso", async () => {
    const atajo = {id: "h6sc", name: "", minutes: 15, actions: [{target: "deshumidificador", do: "off"}]};
    const hr = {id: "hr", name: "hr", variable: "rh", enabled: true, band: 5, source: {op: "single", points: ["clima1/clima"]}, targets: [], outputs: [{role: "deshumidificador", direction: "raises"}], pulse_s: 5, wait_s: 120};
    await conGets({shortcuts: {shortcuts: [atajo]}, controllers: {controllers: [hr]}}, async () => {
      await abrir("atajos");
      const card = $('[data-shortcut-editor="h6sc"]');
      assert(card && $(".atajo-toca", card) && !card.textContent.includes("⚠"), "el atajo avisa por compartir salida con Ambiente");
    });
  });

// Atajos y tareas: Quitar con confirmación, Duplicar, modo y temperatura en la fila, duración entera y CSS.
{
  const h13Tareas = async (fn, semilla = () => []) => {
    const fx = JSON.parse(JSON.stringify(await get("state")));
    // Tareas prueba ambos tipos de salida, aunque la sala dedicada no tenga climate legado.
    const salida = (key, climate) => ({key, climate, on: false, observed: false, manual: false,
      manual_cmd: null, manual_remaining_s: null, owner: "base", cause: "", since_s: 2});
    if (!fx.outputs.some((o) => o.climate)) fx.outputs.push(salida("h13/aire", true));
    if (!fx.outputs.some((o) => !o.climate)) fx.outputs.push(salida("h13/rele", false));
    const outs = {binaria: fx.outputs.find((o) => !o.climate), clima: fx.outputs.find((o) => o.climate)};
    assert(outs.binaria && outs.clima, "el fixture necesita una salida de aire y una binaria");
    const f0 = window.fetch, tasks = [...semilla(fx, outs)], saves = [], orders = [];
    window.fetch = (u, o = {}) => {
      const url = String(u);
      if (url.endsWith("/cp/api/state")) return Promise.resolve(new Response(JSON.stringify(fx)));
      if (url.endsWith("/cp/api/tasks")) {
        if (o.method === "POST") {
          const next = JSON.parse(o.body).tasks; saves.push(next); tasks.splice(0, tasks.length, ...next);
          return Promise.resolve(new Response(JSON.stringify({ok: true, tasks})));
        }
        return Promise.resolve(new Response(JSON.stringify({tasks})));
      }
      if (["/cp/api/manual", "/cp/api/irrigate", "/cp/api/tasks/run"].some((path) => url.endsWith(path)) && o.method === "POST") {
        orders.push({url, body: JSON.parse(o.body)});
        return Promise.resolve(new Response('{"ok":true}'));
      }
      return f0(u, o);
    };
    const set = (key, value) => {
      const el = [...$$("#app [data-draft]")].find((x) => x.dataset.draft === key);
      assert(el, "no aparece el campo " + key); el.value = String(value);
      el.dispatchEvent(new Event("input", {bubbles: true})); el.dispatchEvent(new Event("change", {bubbles: true}));
      return el;
    };
    const guardar = async (nombre, salida, minutos) => {
      const n = saves.length + 1;
      await nuevaTarea();
      set("tarea:nueva:nombre", nombre); set("tarea:nueva:minutos", minutos); set("tarea:nueva:salida", salida.key);
      await until(() => [...$$("#app [data-draft]")].find((x) => x.dataset.draft === "tarea:nueva:salida")?.value === salida.key, "que se actualice la salida elegida");
      await clic($$("button", $("[data-saved-tasks]")).find((b) => b.textContent === "Guardar tarea"));
      await until(() => saves.length === n, "que guarde la tarea");
    };
    try {
      await abrir("control/tareas");
      await until(() => $("[data-saved-tasks]"), "la tarjeta de tareas");
      await fn({fx, outs, tasks, saves, orders, set, guardar});
    } finally { window.fetch = f0; }
  };

  await test("h13 tareas: Quitar tarea pide un segundo toque; el primero no borra ni guarda", () => h13Tareas(async (ctx) => {
    await ctx.guardar("Ventilar", ctx.outs.binaria, 30);
    const boton = () => { const fila = $(".task-row"); return fila ? $$("button", fila).find((b) => /^(Quitar tarea|Confirmar: quitar tarea)$/.test(b.textContent)) : undefined; };
    await until(() => boton(), "el botón Quitar de la fila");
    await clic(boton());
    await until(() => boton()?.textContent === "Confirmar: quitar tarea", "el segundo toque pedido");
    assert(ctx.saves.length === 1 && ctx.tasks.length === 1, "el primer toque guardó o quitó la tarea");
    await clic(boton());
    await until(() => ctx.saves.length === 2 && !$(".task-row"), "que guarde sin la tarea");
    assert(ctx.tasks.length === 0 && ctx.orders.length === 0, "el segundo toque no quitó la tarea");
  }));

  await test("h13 tareas: Duplicar guarda una copia con (copia) por el mismo camino que Guardar y redibuja", () => h13Tareas(async (ctx) => {
    await ctx.guardar("Ventilar", ctx.outs.binaria, 30);
    const row = await until(() => $(".task-row"), "la fila guardada");
    const dup = $$("button", row).find((b) => b.textContent === "Duplicar");
    assert(dup && dup.className === "ghost", "no hay botón Duplicar ghost en la fila");
    await clic(dup);
    await until(() => ctx.saves.length === 2 && $$(".task-row").length === 2, "la copia guardada y dibujada");
    const copia = ctx.tasks[1];
    assert(copia.name === "Ventilar (copia)" && copia.id !== ctx.tasks[0].id && copia.path === ctx.tasks[0].path && copia.body.output === ctx.outs.binaria.key && copia.body.minutes === 30 && ctx.orders.length === 0,
      "la copia no quedó bien: " + JSON.stringify(copia));
  }));

  await test("tareas: pasar a un aire conserva Apagar; sólo Prender se vuelve Frío", () => h13Tareas(async (ctx) => {
    await nuevaTarea();
    const valor = (k) => [...$$("#app [data-draft]")].find((x) => x.dataset.draft === k)?.value;
    const elegir = async (salida) => { ctx.set("tarea:nueva:salida", salida.key); await until(() => valor("tarea:nueva:salida") === salida.key, "la salida " + salida.key); };
    await elegir(ctx.outs.binaria);
    ctx.set("tarea:nueva:accion", "off");
    await elegir(ctx.outs.clima);
    assert(valor("tarea:nueva:accion") === "off", "Apagar pasó a " + valor("tarea:nueva:accion") + " al elegir el aire");
    await elegir(ctx.outs.binaria);
    ctx.set("tarea:nueva:accion", "on");
    await elegir(ctx.outs.clima);
    assert(valor("tarea:nueva:accion") === "cool", "Prender no pasó a Frío en el aire: " + valor("tarea:nueva:accion"));
  }));

  await test("tareas: un borrador a medio escribir frena la salida; el editor sin cambios sale directo", () => h13Tareas(async (ctx) => {
    await nuevaTarea();
    location.hash = "#estado"; await sleep(150);
    assert(!$(".aviso-salida") && location.hash === "#estado", "el editor recién abierto, sin cambios, frenó la salida");
    await abrir("control/tareas");
    await until(() => $("[data-saved-tasks]"), "la tarjeta de tareas");
    await nuevaTarea();
    ctx.set("tarea:nueva:nombre", "Ventilar");
    location.hash = "#estado"; await sleep(150);
    assert(location.hash === "#control/tareas" && $(".aviso-salida") && /Hay cambios sin guardar/.test($(".aviso-salida").innerText), "no frenó la salida de Tareas: " + location.hash);
    await clic($$(".aviso-salida button").find((b) => b.textContent === "Descartar y salir"));
    await until(() => $("#seccion").textContent === "Estado" && !$(".cargando"), "que llegue a Estado");
  }));

  await test("tareas: la zona se elige entre las conectadas; una zona guardada sin salida se conserva", () => h13Tareas(async (ctx) => {
    const zonaDe = (id) => until(() => [...$$("#app [data-draft]")].find((x) => x.dataset.draft === "tarea:" + id + ":zona"), "la zona de " + id);
    await nuevaTarea();
    ctx.set("tarea:nueva:tipo", "riego");
    const nueva = await zonaDe("nueva");
    assert(nueva.tagName === "SELECT" && [...nueva.options].map((o) => o.textContent).join() === "Zona 1" && nueva.value === "1", "la zona no se elige entre las conectadas (el sim tiene la 1): " + nueva.outerHTML.slice(0, 200));
    const fila = await until(() => $$(".task-row").find((r) => r.textContent.includes("Regar vieja")), "la tarea sembrada");
    await clic($$("button", fila).find((b) => b.textContent === "Editar"));
    const vieja = await zonaDe("vieja");
    assert(vieja.value === "5" && vieja.selectedOptions[0].textContent === "Zona 5 (sin salida)", "la zona guardada sin salida no se conservó: " + vieja.value + " · " + vieja.selectedOptions[0]?.textContent);
  }, () => [{id: "vieja", name: "Regar vieja", path: "irrigate", body: {zone: 5, seconds: 30}}]));

  await test("h13 tareas: Duplicar de una tarea sin nombre la llama Tarea (copia)", () => h13Tareas(async (ctx) => {
    const row = await until(() => $(".task-row"), "la tarea sembrada");
    const dup = $$("button", row).find((b) => b.textContent === "Duplicar");
    assert(dup, "no hay Duplicar en la tarea sin nombre");
    await clic(dup);
    await until(() => ctx.saves.length === 1 && ctx.tasks.length === 2, "la copia sin nombre");
    assert(ctx.tasks[1].name === "Tarea (copia)", "la copia sin nombre no se llamó Tarea (copia): " + ctx.tasks[1].name);
  }, (fx, outs) => [{id: "sin-nombre", name: "", path: "manual", body: {output: outs.binaria.key, on: true, minutes: 15}}]));

  await test("h13 tareas: la fila dice Frío a 24 °C y no el modo crudo cool", () => h13Tareas(async () => {
    const row = await until(() => $(".task-row"), "la fila del aire");
    const resumen = row.querySelector("p.mute").textContent;
    assert(resumen.includes("Frío a 24\u00a0°C") && !resumen.includes("cool"), "la fila muestra el modo crudo: " + resumen);
  }, (fx, outs) => [{id: "aire", name: "Enfriar", path: "manual", body: {output: outs.clima.key, on: true, mode: "cool", temp: 24, minutes: 30}}]));

  await test("h13 tareas: Ejecutar con 1.5 min no manda orden y avisa que la duración es entera", () => h13Tareas(async (ctx) => {
    await ctx.guardar("Ventilar", ctx.outs.binaria, 30);
    const row = await until(() => $(".task-row"), "la fila guardada");
    ctx.set("tarea-run:" + ctx.tasks[0].id, "1.5");
    await clic($$("button", row).find((b) => b.textContent === "Ejecutar una vez"));
    await until(() => ctx.orders.length > 0 || $$(".toast").some((t) => /entera/.test(t.textContent)), "la respuesta a 1.5 min");
    assert(ctx.orders.length === 0, "1.5 min mandó una orden: " + JSON.stringify(ctx.orders[0]));
    assert($$(".toast").some((t) => /entera/.test(t.textContent)), "no avisó que la duración tiene que ser entera");
    assert(ctx.saves.length === 1 && ctx.tasks[0].body.minutes === 30, "1.5 mutó la tarea guardada");
  }));

  await test("h13 atajos: el atajo es una baldosa de la grilla tocable (≥ 44 px) y .task-row pasa a dos columnas desde 600 px", () => conAtajos(async () => {
    await abrir("estado");
    await until(() => botonAtajo("presencia"), "los atajos de la portada");
    const b = botonAtajo("presencia"), r = b.getBoundingClientRect();
    assert(b.classList.contains("atajo-icono") && r.height >= 44 && r.width >= 44, "baldosa del atajo: " + b.className + " " + r.width + "×" + r.height);
    const reglas = [...document.styleSheets].flatMap((s) => { try { return [...s.cssRules]; } catch (e) { return []; } });
    assert(reglas.some((m) => /min-width:\s*600px/.test(m.conditionText || "") && [...(m.cssRules || [])].some((r) => r.selectorText === ".task-row" && /minmax/.test(r.style.gridTemplateColumns))), "no hay regla .task-row desde 600 px");
  }));
}

  await test("atajos plegados: cada atajo entra cerrado con un resumen de acciones y minutos que sigue los cambios; el nuevo entra abierto", () => conAtajos(async () => {
    await abrir("atajos");
    const form = editorAtajo("fumigar");
    assert(form?.tagName === "DETAILS" && !form.open, "el atajo entra abierto");
    const resumen = () => $("summary .mute", form).textContent;
    assert(/^\d+ acci(ón|ones)( · \d+ min)?$/.test(resumen()), "resumen: " + resumen());
    const n = Number(resumen().split(" ")[0]);
    await cambiarAtajo($('[data-shortcut-minutes="fumigar"]', form), 45);
    assert(resumen().endsWith(" · 45 min"), "los minutos no siguen: " + resumen());
    await clic($$("button", form).find((b) => b.textContent === "Agregar acción"));
    assert(resumen().startsWith((n + 1) + " acci"), "agregar una acción no actualizó el conteo: " + resumen());
    await clic($("[data-shortcut-add]"));
    assert($$("[data-shortcut-editor]").at(-1).open, "el atajo nuevo entra cerrado");
  }));

  await test("una tarea nueva conserva cambios escritos durante su guardado", () => conAtajos(async (ctx) => {
    const output = ctx.state.outputs.find((o) => o.key === "atajo/ventilador");
    const f0 = window.fetch, pedidos = [];
    const responder = (body) => new Response(JSON.stringify(body), {headers: {"Content-Type": "application/json"}});
    window.fetch = (u, o = {}) => {
      if (String(u).split("/cp/api/")[1] !== "tasks") return f0(u, o);
      if (o.method !== "POST") return Promise.resolve(responder({tasks: []}));
      return new Promise((resolve) => {
        const {tasks} = JSON.parse(o.body);
        pedidos.push({tasks, confirmar: () => resolve(responder({tasks}))});
      });
    };
    const editor = () => $(".tareas-editor");
    try {
      await abrir("control/tareas");
      await clic(boton($("[data-saved-tasks]"), "Nueva tarea"));
      await elegir(campo(editor(), "Salida"), output.key);
      await escribir(campo(editor(), "Nombre de tarea"), "Ventilar");
      boton(editor(), "Guardar tarea").click();
      await until(() => pedidos.length === 1, "el primer POST retenido");
      await escribir(campo(editor(), "Nombre de tarea"), "Ventilar después");
      pedidos[0].confirmar();
      await until(() => visible(editor()) && boton(editor(), "Guardar cambios"), "el editor sigue en la tarea guardada");
      assert(campo(editor(), "Nombre de tarea").value === "Ventilar después" && tareaSucia(), "se perdió lo escrito durante el POST");
      assert(pedidos[0].tasks.length === 1 && pedidos[0].tasks[0].name === "Ventilar", "el primer POST cambió con el borrador nuevo");
      boton(editor(), "Guardar cambios").click();
      await until(() => pedidos.length === 2, "el segundo POST retenido");
      assert(pedidos[1].tasks.length === 1 && pedidos[1].tasks[0].id === pedidos[0].tasks[0].id && pedidos[1].tasks[0].name === "Ventilar después", "el segundo guardado duplicó la tarea o perdió su edición");
      pedidos[1].confirmar();
      await until(() => !visible(editor()), "se cierra tras guardar el último cambio");
    } finally {
      for (const p of pedidos) p.confirmar();
      window.fetch = f0;
      pendiente = null;
    }
  }));
