// Control: controladores, protecciones de salida, extender, causas y carreras.

  await test("CO2 controlador: guardar no manda exhaust_role; el extractor es rol fijo", async () => {
    const gas = {id: "gas", variable: "co2", enabled: true, source: {op: "single", points: ["clima"]}, band: 100,
      targets: [], outputs: [{role: "co2_valvula", direction: "raises"}], pulse_s: 5, wait_s: 120};
    await conEstado((fx) => { sinCo2(fx); fx.controllers.push(co2Vivo({why: "co2_exhaust", active: false})); }, async () => {
      const card = $('[data-control="gas"]');
      const editor = $("details.editor", card); editor.open = true;
      const nombre = [...card.querySelectorAll('input[type="text"]')].find((x) => !x.readOnly);
      assert(nombre, "falta el nombre editable");
      await escribir(nombre, "Gas revisado");
      assert(!$(".barra-guardar button").disabled, "la config editada no se puede guardar");
      const f0 = window.fetch; let guardado;
      window.fetch = (u, o = {}) => {
        if (String(u).endsWith("/cp/api/controllers") && o.method === "POST") {
          guardado = JSON.parse(o.body).controllers;
          return Promise.resolve(new Response('{"ok":true}'));
        }
        return f0(u, o);
      };
      try {
        await clic($(".barra-guardar button"));
        await until(() => guardado, "el guardado del controlador");
        assert(guardado[0].name === "Gas revisado", "el guardado no tomó el nombre editado");
        assert(!("exhaust_role" in guardado[0]), "el guardado todavía manda exhaust_role");
      } finally { window.fetch = f0; }
    }, "controladores", {controllers: {controllers: [gas]}});
  });

  // ---- Cabecera de Control, «Quién maneja cada salida ahora» con un caso por dueño (/state simulado) ----
  await test("control: Quién maneja dice el dueño de cada salida y lleva a quien la maneja", async () => {
    const salida = (key, owner, cause, on = true) => ({key, on, observed: on, manual: owner === "manual", owner, cause, since_s: 12});
    const salidas = [
      {...salida("potencia/aire", "manual", "manual"), manual_cmd: {on: true}, observed: false},
      salida("potencia/deshumidificador", "regla", "regla:r1"),
      salida("potencia/extractor", "controlador", "controlador:hr (demand) Humedad del clima"),
      salida("potencia/luz", "controlador", "luz:horario"),
      salida("potencia/bomba", "respaldo", "presostato"),
      salida("potencia/valvula", "riego", "riego:zona2"),
      salida("potencia/calef", "atajo", "Lavado"),
      salida("potencia/cinta", "base", "regla:r2", false),
      salida("potencia/vieja", "base", "", false),
      {key: "potencia/otra", on: false, observed: false, manual: false, owner: "", cause: "", since_s: 0},
    ];
    await conEstado((fx) => {
      fx.outputs = salidas;
      fx.controllers = [{id: "hr", name: "Humedad del clima", variable: "rh", enabled: true, source: {op: "single", points: ["clima"]}, band: 5, targets: [], outputs: [{role: "extractor", direction: "lowers"}], pulse_s: 5, wait_s: 120}];
      fx.shortcut = {active: true, id: "lavado", name: "Lavado", actions: [], until_epoch: null, remaining_s: 300};
    }, async () => {
      await until(() => $('[data-salida="potencia/aire"]'), "la fila de la salida manual en Quién maneja");
      const fila = (k) => $('[data-salida="' + k + '"]');
      const link = (k) => fila(k).querySelector("a")?.getAttribute("href") ?? null;
      const casos = [
        ["potencia/aire", "Manual · Pidió prender", "#dispositivos"],
        ["potencia/deshumidificador", "Regla «r1»", "#control/reglas/r1"],
        ["potencia/extractor", "Ambiente «Humedad del clima»", "#control/ambiente/hr"],
        ["potencia/luz", "Horario de la fase", "#fases"],
        ["potencia/bomba", "Respaldo: presostato", "#riego"],
        ["potencia/valvula", "Riego", "#riego"],
        ["potencia/calef", "Atajo «Lavado»", "#control/atajos/lavado"],
        ["potencia/cinta", "Orden puntual", "#control/reglas/r2"],
        ["potencia/vieja", "Orden puntual", null],
        ["potencia/otra", "Nadie", null],
      ];
      for (const [k, texto, href] of casos) {
        assert(fila(k), "falta la fila de " + k);
        assert(fila(k).textContent.includes(texto), k + " dice «" + fila(k).textContent + "», falta «" + texto + "»");
        assert(link(k) === href, k + " lleva a " + link(k) + ", debía " + href);
      }
      assert($(".quien-salidas").open === false, "Quién maneja tiene que salir plegado de fábrica");
      assert($(".quien-salidas > summary").textContent === "Quién maneja cada salida1 en manual", "el resumen plegado no cuenta las manuales: " + $(".quien-salidas > summary").textContent);
      assert(!$(".control-prioridad") && $$("a", $(".quien-lista")).every((a) => a.textContent === "Ver origen"), "la prioridad se repite o las acciones no tienen nombre común");
    }, "controladores", {});
  });

  await test("control: Quién maneja va sólo en Ambiente, no en Reglas, Atajos ni Tareas", async () => {
    await abrir("controladores");
    await until(() => $(".quien-lista [data-salida]") || /Sin salidas/.test($(".quien-lista")?.textContent || ""), "Quién maneja en Ambiente");
    assert(!$(".control-prioridad") && $(".quien-salidas"), "Ambiente perdió Quién maneja o repite la prioridad");
    for (const sub of ["reglas", "atajos", "tareas"]) {
      await abrir("control/" + sub);
      assert(!$(".control-prioridad") && !$(".quien-salidas") && !$("#ctl-prioridad-ayuda"), sub + " todavía muestra la prioridad o Quién maneja");
      assert($('#app [role="tablist"] #ctl-tab-' + sub + '[aria-selected="true"]'), sub + " perdió las sub-pestañas");
    }
  });

  // /state no trae nombres: Quién maneja usa el nombre que el usuario le puso al ambiente (/controllers) y la descripción de la regla (/rules).
  await test("control: Quién maneja dice el ambiente con su nombre propio y la regla con su descripción (o su id)", async () => {
    const salida = (key, owner, cause) => ({key, on: true, observed: true, manual: false, owner, cause, since_s: 12});
    const reglas = [{id: "lamparas-antes-del-dia", name: "Lámparas antes del día", enabled: true}, {id: "sin-desc", name: "", enabled: true}];
    const config = {controllers: [{id: "vpd", name: "Deshumedificador", variable: "vpd", enabled: true, source: {op: "single", points: ["clima"]}, band: 0.2, targets: [], outputs: [{role: "deshumidificador", direction: "raises"}], pulse_s: 5, wait_s: 120}]};
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/rules") && !o?.method ? Promise.resolve(new Response(JSON.stringify({rules: reglas}))) : f0(u, o);
    try {
      await conEstado((fx) => {
        fx.outputs = [salida("potencia/deshumidificador", "controlador", "controlador:vpd (demand)"), salida("potencia/luz", "regla", "regla:lamparas-antes-del-dia"),
          salida("potencia/cinta", "base", "regla:sin-desc")];
        fx.controllers = [{id: "vpd", variable: "vpd", active: true, why: "demand", no_data: false, value: 1.0, target: 1.1}];
      }, async () => {
        const fila = (k) => $('[data-salida="' + k + '"]');
        await until(() => fila("potencia/luz")?.textContent.includes("Lámparas"), "la regla con su descripción en Quién maneja: " + fila("potencia/luz")?.textContent);
        assert(fila("potencia/deshumidificador").textContent.includes("Ambiente «Deshumedificador»"), "ambiente: " + fila("potencia/deshumidificador").textContent);
        assert(fila("potencia/luz").textContent.includes("Regla «Lámparas antes del día»"), "regla: " + fila("potencia/luz").textContent);
        assert(fila("potencia/cinta").textContent.includes("Regla «sin-desc»"), "regla sin descripción: " + fila("potencia/cinta").textContent);
      }, "controladores", {controllers: config});
    } finally { window.fetch = f0; }
    assert(causa("regla:sin-desc", [], reglas) === "regla «sin-desc»" && causa("regla:lamparas-antes-del-dia", [], reglas) === "regla «Lámparas antes del día»", "causa (Estado): " + causa("regla:lamparas-antes-del-dia", [], reglas));
  });

  // ---- selectores de puntos y de reglas, sin null suelto ----
  const puntosOfrecidos = (raiz = document) => $$("label.chk[data-punto]", raiz).map((l) => l.dataset.punto);

  await test("control: el selector de puntos no ofrece salidas (potencia/co2 era la válvula)", async () => {
    await abrir("controladores");
    const pts = puntosOfrecidos();
    assert(!pts.includes("potencia"), "ofrece el punto potencia, que es una válvula: " + pts.join(", "));
    for (const p of ["clima", "clima1/clima", "clima2/clima"]) assert(pts.includes(p), "falta el punto " + p);
  });

  await test("control: un punto que la config usa y ya no publica sigue a la vista, marcado ausente", async () => {
    // Un controlador nuevo con una fuente que nadie ofrece se rechaza. El punto se publica como virtual,
    // se guarda el ambiente y después se retira: queda guardado y ya no publica.
    const antes = await get("controllers");
    const virtuales = await get("virtuals");
    try {
      const alta = await post("virtuals", {virtuals: [...virtuales.virtuals, {id: "fantasma", op: "first", points: ["clima"]}]});
      assert(alta.ok, "no se publicó el punto fantasma: " + alta.error);
      const c = JSON.parse(JSON.stringify(antes.controllers[0]));
      c.id = "prueba"; c.source.points = ["fantasma"];
      const r = await post("controllers", {controllers: [...antes.controllers, c]});
      assert(r.ok, "no se guardó el controlador de prueba: " + r.error);
      const baja = await post("virtuals", virtuales);
      assert(baja.ok, "no se retiró el punto fantasma: " + baja.error);
      await abrir("controladores"); abrirEditores();
      const l = $$("label.chk").find((x) => x.dataset.punto === "fantasma");
      assert(l, "no aparece el punto fantasma");
      assert(/ausente/.test(l.innerText), "no dice ausente: " + l.innerText);  // retirado: ausente, no un sensor sin lectura
    } finally {
      await post("controllers", antes);
      await post("virtuals", virtuales);
    }
  });

  await test("flujo control: elegir la fuente de un controlador (promedio de dos puntos) se guarda", async () => {
    const antes = await get("controllers");
    try {
      await abrir("controladores");
      const form = control("hr");
      const op = campo(form, "Fuente");
      op.value = "average"; op.dispatchEvent(new Event("change"));
      marcar(form, "clima", false); marcar(form, "clima1/clima", true); marcar(form, "clima2/clima", true);
      await guardar(0);
      const hr = (await get("controllers")).controllers.find((c) => c.id === "hr");
      assert(hr.source.op === "average", "fuente: " + hr.source.op);
      assert(JSON.stringify(hr.source.points) === JSON.stringify(["clima1/clima", "clima2/clima"]), "puntos: " + JSON.stringify(hr.source.points));
    } finally { await post("controllers", antes); }
  });

  await test("control: promediar la medición se guarda en segundos y 1 o 31 minutos bloquean Guardar", async () => {
    const antes = await get("controllers");
    try {
      await abrir("controladores");
      const form = control("hr");
      const chk = $$("label.chk", form).find((l) => /Promediar la medición/.test(l.textContent)).querySelector("input");
      chk.checked = true; chk.dispatchEvent(new Event("change"));
      const min = campo(form, "Minutos del promedio (de 2 a 30)");
      const guardarBtn = guardarPantalla();
      for (const [valor, ok] of [["1", false], ["31", false], ["5", true]]) {
        min.value = valor; min.dispatchEvent(new Event("input"));
        assert(guardarBtn.disabled === !ok, valor + " minutos: Guardar disabled=" + guardarBtn.disabled);
      }
      await guardar(0);
      const hr = (await get("controllers")).controllers.find((c) => c.id === "hr");
      assert(hr.avg_s === 300, "avg_s: " + hr.avg_s);
    } finally { await post("controllers", antes); }
  });

  await test("control: el ciclo fijo viene apagado, se guarda en segundos, y 9, 61 o salidas opuestas bloquean Guardar", async () => {
    const antes = await get("controllers");
    try {
      const hr0 = antes.controllers.find((c) => c.id === "hr");
      assert(!("cycle_s" in hr0), "el ambiente de fábrica ya trae cycle_s");
      const r = await post("controllers", {controllers: antes.controllers.map((c) => c.id === "hr" ? {...c, outputs: [{role: "deshumidificador", direction: "lowers"}]} : c)});
      assert(r.ok, "no se preparó el ambiente: " + r.error);
      await abrir("controladores");
      const form = control("hr");
      const chk = $$("label.chk", form).find((l) => /Ciclo fijo/.test(l.textContent)).querySelector("input");
      assert(!chk.checked, "el ciclo fijo tiene que venir apagado");
      const min = campo(form, "Minutos del ciclo (de 10 a 60)");
      assert(min.closest("[hidden]"), "los minutos se ven con el modo apagado");
      const frase = () => form.textContent;
      assert(/ y para(n)? al bajar a /.test(frase()), "sin el modo falta la frase de la banda");
      chk.checked = true; chk.dispatchEvent(new Event("change"));
      assert(!min.closest("[hidden]") && min.value === "15", "sugerido: " + min.value);
      assert(/una parte de cada 15\u00a0min/.test(frase()), "la frase no dice el ciclo");
      assert(!/ y para(n)? al bajar a |arranca en /.test(frase()), "sigue diciendo que para en el borde de la banda");
      const guardarBtn = guardarPantalla();
      for (const [valor, ok] of [["9", false], ["61", false], ["", false], ["12.5", false], ["20", true]]) {
        min.value = valor; min.dispatchEvent(new Event("input"));
        assert(guardarBtn.disabled === !ok, valor + " minutos: Guardar disabled=" + guardarBtn.disabled);
      }
      await guardar(0);
      const hr = (await get("controllers")).controllers.find((c) => c.id === "hr");
      assert(hr.cycle_s === 1200, "cycle_s: " + hr.cycle_s);
      const vivo = await until(async () => { const c = (await get("state")).controllers.find((x) => x.id === "hr"); return c && "duty" in c && c; }, "el duty en /state");
      assert(vivo.duty >= 0 && vivo.duty <= 100 && vivo.cycle_left_s >= 0 && vivo.cycle_left_s <= 1200, JSON.stringify(vivo));
      const opuestas = await post("controllers", {controllers: antes.controllers.map((c) => c.id === "hr" ? {...c, cycle_s: 1200, outputs: [{role: "deshumidificador", direction: "lowers"}, {role: "humidificador", direction: "raises"}]} : c)});
      assert(!opuestas.ok, "el master aceptó salidas opuestas con ciclo fijo");
    } finally { await post("controllers", antes); }
  });

  await test("causas: el id del controlador, la regla, el horario de luz y lo manual se leen por su nombre", async () => {
    await conEstado((fx) => {
      fx.controllers = [{id: "hr", variable: "rh", active: true, why: "in_band", no_data: false, value: 55, target: 60},
        {id: "vpd", variable: "vpd", active: true, why: "in_band", no_data: false, value: 1.1, target: 1.1},
        {id: "hr2", variable: "rh", active: true, why: "in_band", no_data: false, value: 55, target: 60}];
      const de = (k, owner, cause) => { const o = fx.outputs.find((x) => x.key === k); o.owner = owner; o.cause = cause; o.since_s = 30; o.manual = owner === "manual"; };
      de("potencia/deshumidificador", "controlador", "controlador:hr (in_band)");
      de("potencia/aire", "controlador", "controlador:vpd (demand)");
      de("potencia/co2", "base", "luz:horario");
      de("riego/bomba", "manual", "manual");
      de("riego/zona1", "regla", "regla:avisar_calor");
    }, async (fx) => {
      // En Estado la causa no se muestra: se prueba el texto que arma quienManda (Riego y Gráficos lo usan).
      const leer = (k) => quienManda(fx.outputs.find((o) => o.key === k), fx.controllers, []);
      assert(!$("#app .causa"), "Estado muestra la causa");
      assert(leer("potencia/deshumidificador") === "Ambiente de humedad 1 · en objetivo", "deshumidificador: " + leer("potencia/deshumidificador"));
      assert(leer("potencia/aire") === "Ambiente de VPD · pide", "aire: " + leer("potencia/aire"));
      assert(leer("potencia/co2") === "Horario de luz", "luz: " + leer("potencia/co2"));
      assert(leer("riego/zona1") === "Regla «avisar_calor»", "regla: " + leer("riego/zona1"));
      const txt = $("#app").innerText;
      assert(!/controlador:|regla:|luz:|in_band|demand/.test(txt), "quedó una clave interna: " + txt);
    });
  });

  await test("causas: lo que no se conoce sale tal cual, con el dueño delante", async () => {
    await conEstado((fx) => {
      fx.controllers = [];
      const a = fx.outputs.find((x) => x.key === "potencia/aire");
      a.owner = "controlador"; a.cause = "controlador:fantasma (in_band)";
      const b = fx.outputs.find((x) => x.key === "riego/bomba");
      b.owner = "respaldo"; b.cause = "algo raro del respaldo"; b.manual = false; a.manual = false;
    }, async (fx) => {
      const leer = (k) => quienManda(fx.outputs.find((o) => o.key === k), fx.controllers, []);
      assert(/fantasma/.test(leer("potencia/aire")), "aire: " + leer("potencia/aire"));
      assert(leer("riego/bomba") === "Respaldo · algo raro del respaldo", "bomba: " + leer("riego/bomba"));
    });
  });

  await test("controladores: el offset de hoja ya no está en el ambiente de VPD ni viaja en su Guardar (es de la sala)", async () => {
    const f0 = window.fetch;
    let guardado = null;
    const c = {id: "hoja", variable: "vpd", source: {op: "average", points: ["clima"]}, targets: [], band: .2,
      outputs: [{role: "deshumidificador", direction: "lowers"}], enabled: true, pulse_s: 5, wait_s: 120};
    window.fetch = (u, o) => {
      if (String(u).endsWith("/cp/api/controllers")) {
        if (o?.method === "POST") { guardado = JSON.parse(o.body); return Promise.resolve(new Response('{"ok":true}')); }
        return Promise.resolve(new Response(JSON.stringify({controllers: [c]})));
      }
      return f0(u, o);
    };
    try {
      await abrir("controladores");
      const form = control("hoja");
      assert(!campo(form, "Offset de hoja °C"), "el ambiente de VPD todavía tiene el campo Offset de hoja");
      await escribir($$("label", form).find((l) => l.firstChild.textContent.startsWith("Banda total")).nextElementSibling, 0.3);
      await clic(guardarPantalla());
      await until(() => guardado, "el Guardar de los ambientes");
      assert(!("leaf_offset" in guardado.controllers[0]), "el ambiente mandó leaf_offset: " + JSON.stringify(guardado.controllers[0]));
    } finally { window.fetch = f0; }
  });

  await test("control: el título dice qué controla (no el id), el identificador no se hace pasar por nombre y las salidas se quitan y agregan", async () => {
    const antes = await get("controllers");
    try {
      await abrir("controladores");
      const hr = control("hr");
      assert($("h2", hr).textContent === "Ambiente de humedad", "el título dice: " + $("h2", hr).textContent);
      assert(!$$("label", hr).some((l) => l.firstChild.textContent === "Nombre"), "el id se sigue mostrando como «Nombre»");
      const ident = campo(hr, "ID");
      assert(ident && ident.value === "hr", "falta el Identificador con el id");
      assert(/Hr\b/.test($("h2", hr).textContent) === false, "el título repite el id");
      const variable = campo(hr, "Mira");
      variable.value = "vpd"; variable.dispatchEvent(new Event("change"));
      assert($("h2", hr).textContent === "Ambiente de VPD", "al cambiar lo que mira el título no sigue: " + $("h2", hr).textContent);
      variable.value = "rh"; variable.dispatchEvent(new Event("change"));
      const salidas = () => $$(".sub", hr).filter((s) => campo(s, "Función"));
      const quitarDe = (s) => $('button[aria-label="Quitar salida"], button[aria-label="Confirmar: quitar salida"]', s);
      const sinSalidas = () => $(".sin-salidas", hr);
      assert(salidas().length === 1 && !quitarDe(salidas()[0]).hidden && sinSalidas().hidden, "con una sola salida también se puede quitar");
      await clic($$("button", hr).find((b) => b.textContent === "Agregar salida"));
      assert(salidas().length === 2 && salidas().every((s) => !$$("button", s).find((b) => b.getAttribute("aria-label") === "Quitar salida").hidden), "con dos salidas se pueden quitar");
      const quitar2 = $$("button", salidas()[1]).find((b) => b.getAttribute("aria-label") === "Quitar salida");
      await clic(quitar2);
      assert(salidas().length === 2 && quitar2.getAttribute("aria-label") === "Confirmar: quitar salida", "el primer toque quitó la salida: " + salidas().length);
      await clic(quitar2);
      assert(salidas().length === 1 && sinSalidas().hidden, "quitar la segunda no dejó una sola");
      await clic(quitarDe(salidas()[0]));
      await clic(quitarDe(salidas()[0]));
      assert(salidas().length === 0 && !sinSalidas().hidden, "sin salidas no dice que sólo vigila");
      assert(/^Sólo vigila, sin prender nada: en objetivo entre /.test($(".frase-banda", hr).textContent), "frase sin salidas: " + $(".frase-banda", hr).textContent);
    } finally { await post("controllers", antes); }
  });

  // El aire ya no es función de un ambiente (lo maneja la página Aire).
  // En temperatura la salida pasa a la primera función que regula T y el sentido se elige sólo en el extractor.
  await test("control: hacia dónde empuja cada salida lo pone el master; se elige sólo en el extractor", async () => {
    const antes = await get("controllers");
    try {
      await abrir("controladores");
      const hr = control("hr");
      const salida = $$(".sub", hr).find((s) => campo(s, "Función"));
      const rol = campo(salida, "Función"), sentido = campo(salida, "Sentido"), fijo = $(".salida-sentido", salida);
      const elegible = () => !sentido.closest("[hidden]");
      const variable = campo(hr, "Mira");
      const mirar = (x) => { variable.value = x; variable.dispatchEvent(new Event("change")); };
      assert(rol.value === "deshumidificador" && fijo.textContent === "Baja la HR" && !elegible(), "deshumidificador en HR: " + fijo.textContent);
      mirar("vpd");
      assert(rol.value === "deshumidificador" && fijo.textContent === "Sube el VPD" && !elegible(), "deshumidificador en VPD: " + fijo.textContent);
      assert(opciones(rol).join() === "deshumidificador,humidificador,extractor", "roles del VPD: " + opciones(rol));
      mirar("temp");
      assert(!opciones(rol).includes("aire") && opciones(rol).includes("extractor"), "roles de la temperatura: " + opciones(rol));
      assert(rol.value === "calefactor" && fijo.textContent === "Sube la temperatura" && !elegible(), "en temperatura el deshumidificador no pasó al calefactor: " + rol.value + " · " + fijo.textContent);
      rol.value = "extractor"; rol.dispatchEvent(new Event("change"));
      assert(elegible() && fijo.textContent === "", "el extractor no deja elegir el sentido");
      assert([...sentido.options].map((o) => o.textContent).join(" | ") === "Baja la temperatura | Sube la temperatura", "sentidos del extractor");
      sentido.value = "raises"; sentido.dispatchEvent(new Event("change"));
      // Los objetivos propios eran de humedad (60 %): vacíos, la temperatura hereda la de la fase.
      for (const i of $$(".targets input", hr)) { i.value = ""; i.dispatchEvent(new Event("input")); }
      await guardar();
      const cfg = (await get("controllers")).controllers.find((c) => c.id === "hr");
      assert(cfg.outputs[0].role === "extractor" && cfg.outputs[0].direction === "raises", "el extractor que sube no se guardó: " + JSON.stringify(cfg.outputs) + " · " + $$(".nota:not([hidden])", hr).map((n) => n.textContent).join(" | "));
    } finally { await post("controllers", antes); }
  });

  await test("control: el nombre es opcional, se guarda con el control, manda en el título y el Identificador queda fijo", async () => {
    const antes = await get("controllers");
    try {
      await abrir("controladores");
      const hr = control("hr");
      const nombre = campo(hr, "Nombre (opcional)");
      assert(nombre && nombre.value === "" && nombre.placeholder === "Ej.: Humedad del clima", "falta el Nombre con su placeholder: " + (nombre && nombre.placeholder));
      assert($("h2", hr).textContent === "Ambiente de humedad", "sin nombre el título es el derivado");
      nombre.value = "  Humedad del clima "; nombre.dispatchEvent(new Event("input"));
      assert($("h2", hr).textContent === "Humedad del clima", "el título no toma el nombre: " + $("h2", hr).textContent);
      await guardar();
      const cfg = (await get("controllers")).controllers.find((c) => c.id === "hr");
      assert(cfg.name === "Humedad del clima", "no se guardó el nombre (con trim): «" + cfg.name + "»");
      await abrir("controladores");
      assert($("h2", control("hr")).textContent === "Humedad del clima" && campo(control("hr"), "Nombre (opcional)").value === "Humedad del clima", "el nombre no vuelve al recargar");
      const ident = campo(control("hr"), "ID");
      assert(ident.readOnly && ident.value === "hr" && ident.closest("details") && !ident.closest("details").open, "el identificador de un control guardado tiene que ser fijo y estar plegado");
      const nombreOtra = campo(control("hr"), "Nombre (opcional)");
      nombreOtra.value = ""; nombreOtra.dispatchEvent(new Event("input"));
      assert($("h2", control("hr")).textContent === "Ambiente de humedad", "sin nombre vuelve al derivado");
      await agregarParaTest("Agregar ambiente");
      const nuevo = $$("#app .card[data-control]").pop();
      const id = campo(nuevo, "ID");
      assert(!id.readOnly && id.value !== "hr" && /^control\d+$/.test(id.value), "el control nuevo tiene que proponer un identificador propio y editable: " + id.value);
      id.value = "hr"; id.dispatchEvent(new Event("input"));
      assert(/Ya hay un ambiente/.test(nota(id).textContent), "un identificador repetido no da error");
    } finally { await post("controllers", antes); }
  });

  await test("control: un ambiente nuevo arranca en la humedad que fija la fase activa y hereda sus objetivos", async () => {
    const antes = await get("controllers"), fases = await get("phases"), st = await get("state");
    try {
      await abrir("controladores");
      await agregarParaTest("Agregar ambiente");
      const nuevo = $$("#app .card[data-control]").pop(), activa = fases.phases.find((p) => p.name === st.phase);
      const esperada = activa && Number.isFinite(activa.day.vpd) ? "vpd" : "rh";
      assert(campo(nuevo, "Mira").value === esperada, "el ambiente nuevo no mira la humedad de la fase: " + campo(nuevo, "Mira").value + " ≠ " + esperada);
      const origen = $(".objetivo-origen", nuevo);
      assert(origen.textContent.startsWith("De la fase"), "el ambiente nuevo no hereda el objetivo de la fase: " + origen.textContent);
      const bandaDe = {rh: 10, vpd: 0.2};
      const campoBanda = $$("label", nuevo).find((l) => /^Banda total/.test(l.firstChild?.textContent || ""))?.nextElementSibling;
      assert(campoBanda && Number(campoBanda.value) === bandaDe[esperada], "la banda de fábrica no es ±5 % / ±0,1 kPa: " + (campoBanda && campoBanda.value));
      // La otra humedad no se hereda (el master no la usa): la web no la muestra como de la fase. La banda sin tocar sigue a la variable.
      const mira = campo(nuevo, "Mira"), otra = esperada === "vpd" ? "rh" : "vpd";
      mira.value = otra; mira.dispatchEvent(new Event("change"));
      assert(origen.textContent.startsWith("La fase no trae"), "la humedad que la fase no fija aparece como heredada: " + origen.textContent);
      assert(Number(campoBanda.value) === bandaDe[otra], "la banda no siguió a la variable: " + campoBanda.value);
    } finally { await post("controllers", antes); }
  });

  await test("control: más de 40 caracteres es error y bloquea Guardar; dos controles con el mismo nombre sólo avisan", async () => {
    const antes = await get("controllers");
    try {
      await abrir("controladores");
      const hr = control("hr"), nombre = campo(hr, "Nombre (opcional)");
      const guardarBtn = guardarPantalla();
      nombre.value = "x".repeat(41); nombre.dispatchEvent(new Event("input"));
      assert(nota(nombre).textContent === "El nombre puede tener hasta 40 caracteres" && !nota(nombre).classList.contains("warn") && guardarBtn.disabled, "41 caracteres tendría que ser error rojo: " + nota(nombre).textContent);
      nombre.value = "é".repeat(40); nombre.dispatchEvent(new Event("input"));
      assert(nota(nombre).hidden && !guardarBtn.disabled, "40 letras acentuadas son 40 caracteres: no es error");
      await agregarParaTest("Agregar ambiente");
      const otro = $$("#app .card[data-control]").pop(), nombre2 = campo(otro, "Nombre (opcional)");
      // Se prueba el aviso de nombre, con una fuente explícita para el control nuevo.
      otro.querySelector('label[data-punto="clima"] input').click();
      nombre2.value = "  É".repeat(1).trim() + "é".repeat(39); nombre2.dispatchEvent(new Event("input"));
      assert(nota(nombre2).classList.contains("warn") && /mismo nombre|otro ambiente/.test(nota(nombre2).textContent) && !guardarBtn.disabled, "el nombre repetido tiene que ser ámbar y dejar guardar: " + nota(nombre2).textContent);
      nombre2.value = "Otro"; nombre2.dispatchEvent(new Event("input"));
      assert(nota(nombre2).hidden, "al cambiar el nombre se va el aviso");
    } finally { await post("controllers", antes); }
  });

  await test("control: el servidor rechaza más de 40 caracteres y la web lo dice en castellano", async () => {
    const antes = await get("controllers");
    const r = await post("controllers", {controllers: antes.controllers.map((c, i) => i ? c : {...c, name: "y".repeat(41)})});
    assert(!r.ok && /40 caracteres/.test(r.error || ""), "el master aceptó 41 caracteres: " + JSON.stringify(r));
    assert(configAmbientes((await get("controllers")).controllers) === configAmbientes(antes.controllers), "el rechazo modificó la configuración");
  });

  await test("control: la causa y la lista del Estado y los gráficos usan el nombre del control, o el derivado si no tiene", async () => {
    const nombrado = (nombre) => (st) => ({controllers: [{...CTRL("hr", "rh", {band: 5, outputs: [{role: "deshumidificador", direction: "lowers"}]}), name: nombre}]});
    const conCausa = (st) => ({...st, controllers: st.controllers.map((c) => c.id === "hr" ? c : c), outputs: st.outputs.map((o) => o.key.endsWith("/deshumidificador") ? {...o, owner: "controlador", cause: "controlador:hr (demand) Humedad del clima"} : o)});
    const eventos = (p) => [[p.to - 7000, "potencia/deshumidificador", "on", "controlador:hr (demand) Humedad del clima"], [p.to - 3000, "potencia/deshumidificador", "off", "controlador:hr (in_band) Humedad del clima"]];
    const de = (texto) => $$("svg.grafico-u .carril-u .tramo").map((t) => t.getAttribute("aria-label").replace(" (orden enviada)", "")).filter((t) => texto.test(t));
    await conHistoria((p) => { const r = completa(p); r.body.events = eventos(p); r.body.contexts = [{at: p.from, utc_offset_s: 0, phase: {...FASES[0], lights_on: "00:00", light_minutes: 1440}, controllers: nombrado("Humedad del clima")().controllers}]; return r; }, async () => {
      await hastaGrafico(2); await elegirEventos(["potencia/deshumidificador"]);
      const t = de(/Deshumidificador prendido/);
      assert(t.length === 1 && /ambiente «Humedad del clima» · pide/.test(t[0]) && !/pide Humedad/.test(t[0]), "gráficos con nombre: " + t);
    }, "graficos", {controllers: nombrado("Humedad del clima"), state: conCausa});
    await conHistoria((p) => { const r = completa(p); r.body.events = eventos(p); r.body.contexts = [{at: p.from, utc_offset_s: 0, phase: {...FASES[0], lights_on: "00:00", light_minutes: 1440}, controllers: nombrado("")().controllers}]; return r; }, async () => {
      await hastaGrafico(2); await elegirEventos(["potencia/deshumidificador"]);
      const t = de(/Deshumidificador prendido/);
      assert(t.length === 1 && /ambiente de humedad · pide/.test(t[0]) && !/Humedad del clima/.test(t[0]), "gráficos sin nombre: " + t);
    }, "graficos", {controllers: nombrado(""), state: conCausa});
    await conHistoria(() => completa({hours: 24, to: 0}), async () => {
      assert(!/ · pide/i.test(salida("potencia/deshumidificador").innerText), "Estado muestra la causa: " + salida("potencia/deshumidificador").innerText);
      const lista = $(".metrics");
      assert(lista && $$("[data-objetivo]", $(".metric.rh", lista)).length === 1 && /Objetivo de (día|noche) [\d,]+\u00a0%$/.test($(".metric.rh [data-objetivo]", lista).textContent), "la métrica no reúne nombre y objetivo en una línea: " + (lista && lista.innerText));
    }, "estado", {controllers: nombrado("Humedad del clima"), state: conCausa});
    await conHistoria(() => completa({hours: 24, to: 0}), async () => {
      assert(!/ · pide/i.test(salida("potencia/deshumidificador").innerText), "Estado muestra la causa: " + salida("potencia/deshumidificador").innerText);
      assert($$(".metric.rh [data-objetivo]").length === 1 && /Objetivo de (día|noche) \d/.test($(".metric.rh [data-objetivo]").textContent), "la métrica sin nombre tiene que mostrar una sola línea de control con su objetivo");
    }, "estado", {controllers: nombrado(""), state: conCausa});
  });

  await test("control: dos controles de lo mismo se numeran (Ambiente de humedad 1 y 2) y una variable nueva cambia el título", async () => {
    const f0 = window.fetch;
    const base = (await get("controllers")).controllers[0];
    window.fetch = (u, o) => String(u).endsWith("/cp/api/controllers") && !(o && o.method === "POST")
      ? Promise.resolve(new Response(JSON.stringify({controllers: [{...base, id: "a"}, {...base, id: "b"}, {...base, id: "c", variable: "vpd"}]}))) : f0(u, o);
    try {
      await abrir("controladores");
      assert($$("#app .card[data-control]").map((c) => $("h2", c).textContent).join() === "Ambiente de humedad 1,Ambiente de humedad 2,Ambiente de VPD", "títulos: " + $$("#app .card[data-control] h2").map((c) => c.textContent));
    } finally { window.fetch = f0; }
  });

  await test("control: los puntos de Fuente y de Sensores virtuales se ven con nombre humano y se guardan con su clave", async () => {
    await abrir("controladores");
    const hr = control("hr");
    const ofrecidos = $$("label.chk[data-punto]", hr).map((l) => [l.dataset.punto, l.childNodes[1].textContent]);
    const de = (clave) => (ofrecidos.find(([k]) => k === clave) || [])[1];
    assert(de("clima") === "Clima" && de("clima1/clima") === "Clima 1" && de("clima2/clima") === "Clima 2", "puntos: " + JSON.stringify(ofrecidos));
    assert(!$$("label.chk[data-punto]").some((l) => /\//.test(l.childNodes[1].textContent)), "queda una clave cruda como nombre");
    const textoPuntos = $$("label.chk[data-punto]", hr).map((l) => l.innerText).join(" | ");
    assert(/humedad/.test(textoPuntos) && !/\b(rh|vpd_leaf)\b/.test(textoPuntos), "las variables van en español: " + textoPuntos);
    await abrir("dispositivos");
    assert($$("label.chk[data-punto]", tarjeta("Sensores virtuales")).length > 0, "los sensores virtuales no ofrecen puntos");
  });

  await test("control: la tabla de objetivos tiene Día y Noche una sola vez arriba, una fila por fase y «Salidas» como subtítulo", async () => {
    await abrir("controladores");
    const hr = control("hr");
    const tabla = $(".targets", hr), filas = $$(".targets-fila", tabla);
    assert(filas.length === 4, "hay " + filas.length + " filas (un encabezado y tres fases)");
    // El marcador «Falta» va en el DOM oculto cuando no corresponde; cuenta sólo el texto visible.
    const visibleTxt = (s) => { const c = s.cloneNode(true); c.querySelectorAll("[hidden]").forEach((n) => n.remove()); return c.textContent.trim(); };
    const textos = filas.map((f) => $$(":scope > span", f).filter((s) => !s.closest("[hidden]")).map(visibleTxt).filter(Boolean).join("|"));
    assert(textos[0] === "Día|Noche" && textos.slice(1).join() === "Vegetativo,Floración,Secado", "filas: " + textos);
    assert($$("label", tabla).length === 0 && !/\bFase\b/.test(tabla.innerText), "la tabla repite «Fase» o etiquetas por fila: " + tabla.innerText);
    assert($$("input", tabla).length === 6 && $$("input", tabla).every((i) => /^(Día|Noche) · /.test(i.getAttribute("aria-label"))), "los inputs no llevan nombre accesible");
    const vege = filas[1], dia = $$("input", vege)[0].getBoundingClientRect(), noche = $$("input", vege)[1].getBoundingClientRect(), cab = $$(":scope > span", filas[0]);
    assert(Math.abs(cab[1].getBoundingClientRect().left - dia.left) < 2 && Math.abs(cab[2].getBoundingClientRect().left - noche.left) < 2, "Día y Noche no quedan sobre sus columnas");
    const subtitulos = $$("h3.subtitulo", hr).filter((h) => !h.closest("[hidden]")).map((h) => h.textContent);
    assert(subtitulos.join() === "Salidas,Objetivo por fase", "subtítulos: " + subtitulos);
  });

  await test("protecciones de salida: colapsables, en orden, con descanso no menor que el mínimo apagado", async () => {
    await conAvanzado("potencia", async (card) => {
      const sal = $("#salida-1", card);
      assert(sal && sal.tagName === "DETAILS" && !sal.open, "las protecciones de la salida tendrían que ir en un Avanzado propio, cerrado");
      assert($("summary", sal).textContent.startsWith("Avanzado"), "el resumen dice: " + $("summary", sal).textContent);
      const etiquetas = $$("label", sal).map((l) => l.firstChild.textContent);
      const pos = (t) => etiquetas.indexOf(t);
      assert(pos("Mínimo prendido (s)") >= 0 && pos("Mínimo prendido (s)") < pos("Mínimo apagado (s)") && pos("Mínimo apagado (s)") < pos("Tope de marcha")
        && pos("Tope de marcha") < pos("Marcha acumulada (s)") && pos("Marcha acumulada (s)") < pos("Descanso (s)"), "orden de los campos: " + etiquetas);
      assert($$("details.avanzado-salida", card).length === 2, "una por salida");
      sal.open = true;
      const apagado = ajuste(sal, "Mínimo apagado (s)");
      const descanso = ajuste(sal, "Descanso (s)");
      await apagado.poner(600);
      await descanso.poner(300);
      assert(descanso.err() && descanso.btn.disabled && descanso.msg.textContent.includes("600"), "descanso menor que el mínimo apagado: " + descanso.msg.textContent);
      assert($("summary", sal).textContent.includes("corregir") && $("summary", sal).classList.contains("mal"), "el resumen cerrado tendría que avisar: " + $("summary", sal).textContent);
      await descanso.poner(600);
      assert(!descanso.err() && !descanso.btn.disabled, "descanso igual al mínimo apagado es válido");
      await apagado.poner(300);
      await descanso.poner(900);
      assert($("summary", sal).textContent === "Avanzado", "sin errores el resumen vuelve: " + $("summary", sal).textContent);
    });
  });

  await test("protecciones de salida: el tope por duty se convierte a los números del nodo y vuelve a mostrarse como duty", async () => {
    const original = {};
    for (const c of ["min prendido", "min apagado", "max prendido", "descanso"]) original[c] = await valorNodo("potencia", "number/Salida 1 " + c);
    try {
      await conAvanzado("potencia", async (card) => {
        const sal = $("#salida-1", card);
        sal.open = true;
        const modo = campo(sal, "Tope de marcha");
        await elegir(modo, "duty");
        const pct = ajuste(sal, "Duty máximo (%)");
        const ventana = ajuste(sal, "Ventana (min)");
        await pct.poner(90);
        await ventana.poner(60);
        assert(!pct.err() && !ventana.err() && !pct.btn.disabled, "90\u00a0% en 60\u00a0min es válido");
        assert(campo(sal, "Marcha acumulada (s)").value === "3240" && campo(sal, "Descanso (s)").value === "360",
          "90\u00a0% / 60\u00a0min = 3240\u00a0s + 360\u00a0s: " + campo(sal, "Marcha acumulada (s)").value + " + " + campo(sal, "Descanso (s)").value);
        assert($("#duty-salida-1", card).textContent.includes("≈ 90\u00a0%"), "la nota dice: " + $("#duty-salida-1", card).textContent);
        await pct.poner(0);
        assert(pct.err() && pct.btn.disabled, "0\u00a0% es un rojo que bloquea");
        await pct.poner(100);
        assert(pct.err() && pct.btn.disabled, "100\u00a0% también");
        await pct.poner(97);
        assert(pct.warn() && !pct.btn.disabled, "más de 95\u00a0% es ámbar y deja guardar");
        await ventana.poner(0);
        assert(ventana.err() && pct.btn.disabled, "ventana 0 es rojo");
        await pct.poner(90);
        await ventana.poner(60);
        await clic(pct.btn);
        // Son dos órdenes al nodo: esperar las dos, no sólo la primera.
        for (let i = 0; i < 50 && ((await valorNodo("potencia", "number/Salida 1 max prendido")) !== 3240 || (await valorNodo("potencia", "number/Salida 1 descanso")) !== 360); i++) await sleep(100);
        assert((await valorNodo("potencia", "number/Salida 1 max prendido")) === 3240 && (await valorNodo("potencia", "number/Salida 1 descanso")) === 360, "no llegaron los dos números al nodo");
      });
      await conAvanzado("potencia", async (card) => {
        const sal = $("#salida-1", card);
        assert(campo(sal, "Tope de marcha").value === "duty", "al abrir, los números redondos tendrían que mostrarse como duty");
        assert(campo(sal, "Duty máximo (%)").value === "90" && campo(sal, "Ventana (min)").value === "60", "duty al abrir: " + campo(sal, "Duty máximo (%)").value);
        // Con un mínimo apagado más alto que el descanso que sale, el descanso sube a ese mínimo.
        const apagado = ajuste(sal, "Mínimo apagado (s)");
        await apagado.poner(600);
        assert(campo(sal, "Descanso (s)").value === "600", "el descanso no baja del mínimo apagado: " + campo(sal, "Descanso (s)").value);
      });
    } finally {
      for (const c of ["min apagado", "min prendido", "max prendido", "descanso"]) await post("devices/setting", {device: "potencia", entity: "number/Salida 1 " + c, value: original[c]});
    }
  });

  await test("CO2 manual: prender pide segundos (60 por default, 1-300) y OK manda minutes = s/60; nada se manda antes", async () => {
    for (const k of Object.keys(drafts)) if (k.startsWith("seg:")) delete drafts[k];
    await conOrdenes((llamadas) => conPanelesManualesParaTest(["potencia/co2"], async (panelDe) => {
      const fila = () => panelDe("potencia/co2");
      const boton = (texto) => $$("button", fila()).find((b) => b.dataset.modo === texto || b.textContent === texto);
      const seg = () => campo(fila(), "Segundos");
      await clic(boton("ON"));
      assert(llamadas.length === 0, "ON de CO₂ mandó orden sin pedir segundos: " + JSON.stringify(llamadas));
      assert(seg() && seg().value === "60", "los segundos no arrancan en 60");
      await escribir(seg(), 0); assert(boton("OK").disabled, "OK acepta 0 s");
      await escribir(seg(), 301); assert(boton("OK").disabled, "OK acepta 301 s");
      await escribir(seg(), 90); assert(!boton("OK").disabled, "90 s no habilita OK");
      await clic(boton("OK"));
      assert(llamadas.length === 1 && llamadas[0].path === "manual" && llamadas[0].body.minutes === 1.5, JSON.stringify(llamadas));
    }));
  });

  await test("CO2 manual: con el sensor caído el ON sale deshabilitado y dice por qué; el OFF sigue", async () => {
    for (const motivo of ["sin lectura de CO2", "sin sensor de CO2", "CO2 en el tope de 2000 ppm"]) {
      await conOrdenes((llamadas) => conEstado((fx) => {
        fx.co2_guard = {...fx.co2_guard, reading_block: motivo, ppm: null};
      }, () => conPanelesManualesParaTest(["potencia/co2"], async (panelDe) => {
        const fila = panelDe("potencia/co2");
        const boton = (texto) => $$("button", fila).find((b) => b.dataset.modo === texto || b.textContent === texto);
        assert(boton("ON")?.disabled, motivo + ": el ON de CO₂ sigue habilitado");
        const aviso = $(".co2-sin-manual", fila);
        assert(aviso && aviso.textContent.includes(motivo), motivo + ": no dice por qué: " + (aviso?.textContent || "nada"));
        await clic(boton("ON"));
        assert(llamadas.length === 0 && !campo(fila, "Segundos")?.offsetParent, motivo + ": el ON deshabilitado abrió el plazo o mandó una orden");
        assert(!boton("OFF").disabled, motivo + ": el OFF de CO₂ tiene que seguir andando");
      })));
    }
  });

  await test("CO2 manual: OFF no tiene plazo (minutes 0, queda hasta AUTO)", async () => {
    manualHistory.delete("potencia/co2");
    await conOrdenes((llamadas) => conPanelesManualesParaTest(["potencia/co2"], async (panelDe) => {
      const boton = (texto) => $$("button", panelDe("potencia/co2")).find((b) => b.dataset.modo === texto || b.textContent === texto);
      await clic(boton("OFF"));
      await until(() => llamadas.length === 1, "orden OFF de CO₂");
      assert(llamadas[0].path === "manual" && llamadas[0].body.on === false && llamadas[0].body.minutes === 0, "OFF de CO₂ no quedó sin plazo: " + JSON.stringify(llamadas));
    }));
    manualHistory.delete("potencia/co2");
  });

  await test("CO2 manual: Deshacer de un ON vuelve al OFF sin plazo, no a un plazo de segundos", async () => {
    for (const k of Object.keys(drafts)) if (k.startsWith("seg:")) delete drafts[k];
    manualHistory.delete("potencia/co2");
    await conOrdenes((llamadas) => conEstado((fx) => {
      fx.outputs.forEach((o) => { o.manual = false; o.manual_cmd = null; });
      Object.assign(fx.outputs.find((x) => x.key === "potencia/co2"), {manual: true, owner: "manual", manual_cmd: {on: false}, manual_remaining_s: null, manual_until_s: null});
    }, () => conPanelesManualesParaTest(["potencia/co2"], async (panelDe) => {
      const boton = (texto) => $$("button", panelDe("potencia/co2")).find((b) => b.dataset.modo === texto || b.textContent === texto);
      await clic(boton("OFF"));
      await until(() => llamadas.length === 1, "orden OFF de CO₂");
      await clic(boton("ON"));
      await clic(boton("OK"));
      await until(() => llamadas.length === 2, "orden ON de CO₂ con segundos");
      await until(() => $$(".toast button").some((b) => b.textContent === "Deshacer"), "Deshacer del ON de CO₂");
      await clic($$(".toast button").find((b) => b.textContent === "Deshacer"));
      await until(() => llamadas.length === 3, "restauración del OFF de CO₂");
      assert(llamadas[2].body.on === false && llamadas[2].body.minutes === 0, "Deshacer dejó CO₂ con plazo: " + JSON.stringify(llamadas[2]));
    })));
    manualHistory.delete("potencia/co2");
  });

  await test("validación: umbrales iguales o invertidos bloquean guardar y relacion valida habilita", async () => {
    // El modo de las luces se elige en Luces: el GET de la sala dice «sensor» (sin tocar el master) para que Luces pida los lux.
    const sala=await get("room"),f0=window.fetch;let posts=0;
    window.fetch=(u,o)=>{if(String(u).includes("/cp/api/room")&&o?.method==="POST")posts++;if(String(u).endsWith("/cp/api/room")&&!o?.method)return Promise.resolve(new Response(JSON.stringify({...sala,light_mode:"sensor"}),{status:200,headers:{"Content-Type":"application/json"}}));return f0(u,o);};
    try {await abrir("luces");const card=$("[data-luces-modo]").closest(".card"),on=campo(card,"Prende con lux ≥"),off=campo(card,"Apaga con lux ≤"),button=guardarPantalla();
      await escribir(on,100);for(const bad of [100,200]){await escribir(off,bad);assert(button.disabled,"umbrales invalidos permiten guardar");button.click();assert(posts===0,"umbrales invalidos enviados");assert(card.textContent.includes("el de apagar tiene que ser menor que el de prender"),"falta motivo de umbrales");}await escribir(off,50);assert(!button.disabled,"umbrales validos bloqueados");}
    finally {window.fetch=f0;pendiente=null;}
  });

  await test("cambios sin guardar: Control y Reglas también lo avisan, y limpios no frenan la navegación", async () => {
    await abrir("control/ambiente");
    assert($(".barra-guardar .sin-guardar").hidden, "limpio no avisa");
    await escribir(campo(control("hr"), "Banda total (puntos)"), 7);
    assert(!$(".barra-guardar .sin-guardar").hidden, "Control no avisa del cambio");
    pendiente = null;
    await conReglas([REGLA], async () => {
      await abrir("reglas");
      assert($(".sin-guardar").hidden, "Reglas limpio no avisa");
      await escribir($$("input", tarjeta("Prueba")).find((i) => i.value === "28"), 29);
      assert(!$(".sin-guardar").hidden, "Reglas no avisa del cambio");
      pendiente = null;
    });
    await abrir("estado");
    location.hash = "#ajustes"; await sleep(250);
    assert(location.hash === "#ajustes" && !$(".aviso-salida"), "una pantalla sin cambios no pregunta nada");
  });

  await test("histéresis: salidas opuestas cruzan la misma banda centrada", async () => {
    const fases = (await get("phases")).phases;
    const c = {id: "prueba", name: "", variable: "rh", enabled: true,
      source: {op: "single", points: ["clima"]},
      targets: fases.map(p => ({phase: p.name, day: 60, night: 60})), band: 5,
      outputs: [{role: "deshumidificador", direction: "lowers"}, {role: "humidificador", direction: "raises"}],
      pulse_s: 5, wait_s: 120};
    // El sim no vincula humidificador: se le da vínculo y salida acá, si no la frase avisa que falta asignarlo.
    const dispositivos = {devices: [{id: "clima1", kind: "clima", driver: "esphome", host: "192.0.2.1", status: "ok", links: [
      {entity: "switch/Relé", key: "clima1/rele", role: "deshumidificador"}, {entity: "switch/Humidificador", key: "clima1/humidificador", role: "humidificador"}]}]};
    const salidas = (fx) => {
      const base = fx.outputs[0];
      fx.outputs = [{...base, key: "clima1/rele", on: false, manual: false}, {...base, key: "clima1/humidificador", on: false, manual: false}];
    };
    await conEstado(salidas, async () => {
      const texto = $(".frase-banda", control("prueba")).textContent;
      const u = n => conUnidad(n, "rh");
      // Banda total 5: ambos sentidos cruzan los mismos bordes 57,5 y 62,5.
      assert(texto === "El deshumidificador prende arriba de " + u(62.5) + " y para al bajar a " + u(57.5)
        + ". El humidificador prende debajo de " + u(57.5) + " y para al llegar a " + u(62.5) + ".", "bandas: " + texto);
    }, "controladores", {devices: dispositivos, controllers: {controllers: [c]}});
  });

  await test("control: cada control abre con un resumen (variable: objetivo · mide punto) y una frase de quién prende cuándo; los objetivos vacíos muestran el heredado", async () => {
    await abrir("controladores");
    const c = control("hr");
    assert(/^Humedad: objetivo 60\u00a0% \((fijo|de la fase), (día|noche)\) · mide .+$/.test($(".resumen", c).textContent), "resumen: " + $(".resumen", c).textContent);
    assert(/^El deshumidificador prende arriba de 62,5\u00a0% y para al bajar a 57,5\u00a0%\.$/.test($(".frase-banda", c).textContent), "frase: " + $(".frase-banda", c).textContent);
    // Las filas siguen el orden de las fases; una fase que fija VPD no le da objetivo a un control de humedad (como el master).
    const fases = (await get("phases")).phases, filas = $$(".targets-fila:not(.targets-cab)", c);
    const vacios = filas.flatMap((fila, i) => $$("input", fila).map((inp, j) => ({inp, sp: fases[i][j ? "night" : "day"]}))).filter((x) => x.inp.value === "");
    assert(vacios.length && vacios.some((x) => Number.isFinite(x.sp.rh)), "la sala simulada no tiene una fase por humedad con la casilla vacía");
    assert(vacios.every((x) => (x.inp.placeholder !== "") === Number.isFinite(x.sp.rh)), "los objetivos vacíos no muestran el de la fase (y sólo ése): " + vacios.map((x) => x.inp.placeholder + "/" + x.sp.rh));
    await escribir(campo(c, "Banda total (puntos)"), 3);
    assert(/arriba de 61,5\u00a0% y para al bajar a 58,5\u00a0%/.test($(".frase-banda", c).textContent), "la frase no sigue a la banda: " + $(".frase-banda", c).textContent);
    pendiente = null;
  });

  await test("control HR: objetivo 60 y banda total 5 dicen prende arriba de 62,5 % y para al bajar a 57,5 %, con la unidad puntos", async () => {
    await abrir("controladores");
    const c = control("hr");
    await escribir(campo(c, "Banda total (puntos)"), 5);
    assert(/arriba de 62,5 % y para al bajar a 57,5 %/.test($(".frase-banda", c).textContent), "frase: " + $(".frase-banda", c).textContent);
    pendiente = null;
  });

  await test("control: el objetivo resumido dice si es fijo o de la fase y si rige el día o la noche", async () => {
    for (const [luz, palabra] of [["on", "día"], ["off", "noche"]]) {
      await conEstado((fx) => { fx.light.state = luz; }, async () => {
        const c = control("hr");
        assert(new RegExp("objetivo [\\d,]+\u00a0% \\((fijo|de la fase), " + palabra + "\\)").test($(".resumen", c).textContent), luz + ": " + $(".resumen", c).textContent);
        pendiente = null;
      }, "controladores");
    }
  });

  await test("control: Quitar ambiente pide un segundo toque antes de quitarlo", async () => {
    await abrir("controladores");
    const c = control("hr");
    assert(c, "no está el control hr");
    const quitar = $$("button", c).find((b) => b.textContent === "Quitar ambiente");
    assert(quitar, "no hay Quitar ambiente en hr");
    await clic(quitar);
    assert(control("hr") === c && quitar.textContent === "Confirmar: quitar ambiente", "el primer toque quitó el control: " + quitar.textContent);
    await clic(quitar);
    assert(!control("hr"), "el segundo toque no quitó el control");
    pendiente = null;
  });

  // Extensión y estado: fixtures del contrato fase 2, sin esperar vencimientos ni equipos reales.
  const conManualTemporizado = async (cmd, fn) => conEstado((fx) => {
    fx.outputs.forEach((o) => { o.manual = false; o.manual_cmd = null; });
    const o = fx.outputs.find((x) => x.key === "potencia/aire");
    Object.assign(o, {manual: true, owner: "manual", climate: true, on: false, observed: null,
      manual_cmd: cmd, manual_remaining_s: 120, manual_until_s: null});
  }, async (fx) => {
    const key = "potencia/aire", prev = manualHistory.get(key);
    manualHistory.delete(key); // manual creado fuera de esta sesión, incluso sin hora civil
    try { await fn(fx, key); } finally { if (prev) manualHistory.set(key, prev); else manualHistory.delete(key); }
  }, "controladores");

  const botonExtender = (key) => $$(".manual-activa[data-key] button").find((b) => b.closest(".manual-activa").dataset.key === key && b.textContent === "Extender 15\u00a0min");

  await test("extender: POST dedicado, sin reenviar ON/modo/temperatura/nivel, y refresca el restante", async () => {
    for (const cmd of [{on: true, mode: "cool", temp: 23.5, level: 35}, {on: false, mode: "", temp: 24}, {on: true}]) {
      await conManualTemporizado(cmd, async (fx, key) => {
        const f0 = window.fetch, pedidos = []; let estados = 0, completar;
        window.fetch = (u, opt) => {
          if (String(u).endsWith("/cp/api/state")) estados++;
          if (opt?.method !== "POST") return f0(u, opt);
          pedidos.push({url: String(u), body: JSON.parse(opt.body)});
          return new Promise((resolve) => { completar = () => {
            const o = fx.outputs.find((x) => x.key === key); o.manual_remaining_s = 1020;
            resolve(new Response(JSON.stringify({ok: true, key, manual_remaining_s: 1020, manual_until_s: null}), {status: 200}));
          }; });
        };
        try {
          const b = botonExtender(key); assert(b, "falta Extender para un aire creado fuera de la sesión");
          b.click(); b.click();
          assert(b.disabled && pedidos.length === 1, "no bloquea el doble clic durante el POST");
          completar();
          await until(() => estados > 0 && /17\u00a0min/.test($(".manual-activa").innerText), "el restante después de extender");
          assert(botonExtender(key) === b && !b.disabled, "el refresco reemplazó el botón o lo dejó bloqueado");
          assert(pedidos.length === 1 && pedidos[0].url === "/cp/api/manual/extend", "reenvió una orden: " + JSON.stringify(pedidos));
          assert(JSON.stringify(pedidos[0].body) === JSON.stringify({key, minutes: 15}), "body: " + JSON.stringify(pedidos[0].body));
          assert(estados > 0 && /17\u00a0min/.test($(".manual-activa").innerText), "no refrescó el restante del master");
          assert(JSON.stringify(fx.outputs.find((o) => o.key === key).manual_cmd) === JSON.stringify(cmd), "cambió la orden aceptada");
          assert(!$(".toast:last-child button"), "extender no tiene una operación inversa: no debe ofrecer Deshacer");
        } finally { window.fetch = f0; }
      });
    }
    await conEstado((fx) => { fx.outputs.forEach((o) => Object.assign(o, {manual: true, manual_remaining_s: null})); }, async () => {
      assert(!$$(".manual-activa button").some((b) => b.textContent === "Extender 15\u00a0min"), "ofrece extender un manual indefinido");
    }, "controladores");
  });

  await test("manuales activos: el plazo arranca como el manual vigente y «Cambiar duración» sigue abierto tras el refresco de 5 s", async () => {
    await conEstado((fx) => {
      fx.outputs.forEach((o) => { o.manual = false; o.manual_cmd = null; });
      Object.assign(fx.outputs.find((x) => x.key === "potencia/aire"), {manual: true, owner: "manual", on: false,
        manual_cmd: {on: false}, manual_remaining_s: null, manual_until_s: null});
    }, async (fx) => {
      const fila = () => $(".manual-activa[data-key='potencia/aire']"), vieja = fila();
      delete drafts["forever:potencia/aire"]; delete drafts["abierto:potencia/aire"]; go();  // sin borradores de tests anteriores
      await until(() => fila() && fila() !== vieja, "pintar sin borradores", 8000);
      const fila0 = fila(), off = () => $$("button", fila()).find((b) => b.dataset.modo === "OFF");
      assert(fila0 && off()?.textContent === "OFF" && /sin plazo/i.test($(".nota-manual", fila0).textContent), "un manual sin vencimiento muestra el plazo de fábrica: " + $(".nota-manual", fila0)?.textContent);
      $("details.campos-manual summary", fila0).click();
      await until(() => $("details.campos-manual", fila0).open, "abrir Cambiar duración");
      const plegado = $("details.campos-manual", fila0);
      fx.outputs.find((x) => x.key === "potencia/aire").manual_remaining_s = 600;
      await until(() => /10\u00a0min/.test($(".manual-cab", fila()).innerText), "el refresco del plazo manual", 8000);
      assert(fila() === fila0 && plegado.isConnected && plegado.open, "el refresco sustituyó la fila o cerró Cambiar duración");
    }, "controladores");
  });

  await test("extender: CO₂ no ofrece Extender 15 min ni encendida ni apagada (el master rechaza toda extensión de CO₂)", async () => {
    for (const [cmd, ofrece] of [[{on: true}, false], [{on: false}, false]]) {
      await conEstado((fx) => {
        fx.outputs.forEach((o) => { o.manual = false; o.manual_cmd = null; });
        Object.assign(fx.outputs.find((x) => x.key === "potencia/co2"), {manual: true, owner: "manual", manual_cmd: cmd, manual_remaining_s: 120, manual_until_s: null});
      }, async () => {
        assert(!!botonExtender("potencia/co2") === ofrece, "Extender 15 min con CO₂ " + (cmd.on ? "encendida" : "apagada") + " debía " + (ofrece ? "mostrarse" : "ocultarse"));
      }, "controladores");
    }
  });

  await test("extender: muestra literal los dos 409 y el 400, libera el botón y permite reintentar", async () => {
    for (const [status, error] of [[409, "no hay manual temporizado activo"], [409, "salida pausada por atajo"], [400, "minutos no válidos"]]) {
      await conManualTemporizado({on: true, mode: "cool", temp: 23.5}, async (fx, key) => {
        const f0 = window.fetch, pedidos = []; let estados = 0;
        window.fetch = (u, opt) => {
          if (String(u).endsWith("/cp/api/state")) estados++;
          if (opt?.method !== "POST") return f0(u, opt);
          pedidos.push(String(u));
          return Promise.resolve(new Response(JSON.stringify({error}), {status}));
        };
        try {
          const b = botonExtender(key); assert(b, "falta Extender");
          await clic(b);
          await until(() => !b.disabled && $(".toast:last-child")?.textContent === error, "el error literal " + status);
          assert(estados === 0 && fx.outputs.find((o) => o.key === key).manual_remaining_s === 120, "refrescó como si hubiera extendido");
          await clic(b);
          assert(pedidos.length === 2 && pedidos.every((u) => u === "/cp/api/manual/extend"), "no reintentó en el endpoint dedicado");
        } finally { window.fetch = f0; }
      });
    }
  });

  await test("carrera: un controladores que llega después de cambiar a Estado no frena el refresco de Estado", async () => {
    await abrir("estado");
    const f0 = window.fetch;
    let ctrlN = 0, stateN = 0, liberar;
    const retenido = new Promise((r) => { liberar = r; });
    window.fetch = (u, o) => {
      const s = String(u);
      if (s.endsWith("/cp/api/state")) stateN++;
      if (s.endsWith("/cp/api/controllers") && ++ctrlN === 1) return retenido.then(() => f0(u, o));
      return f0(u, o);
    };
    try {
      location.hash = "#controladores";
      await until(() => ctrlN === 1, "que controladores pida sus datos");
      location.hash = "#estado";
      await until(() => $("#app").dataset.pantalla === "estado" && !$(".cargando") && $("#app").children.length, "que dibuje Estado");
      liberar();
      await sleep(300);  // llega la respuesta retenida y corre la continuación de controladores
      const antes = stateN;
      await sleep(4500);  // Estado refresca cada 2 s: sin su timer no hay ni una lectura nueva
      assert(stateN - antes >= 1, "Estado dejó de refrescarse: " + (stateN - antes) + " lecturas en 4,5\u00a0s");
    } finally { window.fetch = f0; }
  });

  await test("control: una respuesta /state vieja no pisa el estado manual más nuevo", async () => {
    await abrir("estado");
    const base = await get("state"), f0 = window.fetch, si = window.setInterval;
    const viejo = JSON.parse(JSON.stringify(base)), nuevo = JSON.parse(JSON.stringify(base));
    for (const o of viejo.outputs) Object.assign(o, {manual: false, manual_cmd: null, manual_remaining_s: null});
    for (const o of nuevo.outputs) Object.assign(o, {manual: false, manual_cmd: null, manual_remaining_s: null});
    Object.assign(nuevo.outputs.find((o) => o.key === "potencia/aire"),
      {manual: true, owner: "manual", on: true, observed: true, manual_cmd: {on: true}, manual_remaining_s: 120});
    let armado = false, pedidos = 0, liberarViejo = null;
    window.setInterval = (fn, ms, ...args) => si(fn, ms === 5000 ? 25 : ms, ...args);
    window.fetch = (u, o) => {
      if (!String(u).endsWith("/cp/api/state")) return f0(u, o);
      if (!armado) return Promise.resolve(new Response(JSON.stringify(viejo), {status: 200}));
      pedidos++;
      if (pedidos === 1) return new Promise((resolve) => {
        liberarViejo = () => resolve(new Response(JSON.stringify(viejo), {status: 200}));
      });
      return Promise.resolve(new Response(JSON.stringify(nuevo), {status: 200}));
    };
    try {
      await abrir("controladores");
      armado = true;
      await until(() => pedidos >= 2, "dos sondeos de manuales");
      await until(() => $(".manual-activa[data-key='potencia/aire']"), "el estado más nuevo");
      clearInterval(timer); timer = null;
      liberarViejo();
      await sleep(80);
      assert($(".manual-activa[data-key='potencia/aire']"), "la respuesta anterior borró el manual vigente");
    } finally {
      armado = false; liberarViejo?.(); window.fetch = f0; window.setInterval = si;
      await abrir("estado");
    }
  });

  await test("carrera: navegar mientras se guarda controladores no vuelve a cargar la pantalla nueva", async () => {
    await abrir("controladores");
    const f0 = window.fetch, cargas = [];
    let enviado = 0, liberar;
    const retenido = new Promise((r) => { liberar = r; });
    window.fetch = (u, o) => {
      if (String(u).endsWith("/cp/api/controllers") && o?.method === "POST") { enviado++; return retenido.then(() => new Response('{"ok":true}')); }
      return f0(u, o);
    };
    const vig = new MutationObserver((ms) => ms.forEach((m) => m.addedNodes.forEach((n) => { if (n.classList?.contains("cargando")) cargas.push(n); })));
    try {
      await escribir(campo(control("hr"), "Banda total (puntos)"), 7);
      await clic(guardarPantalla());
      await until(() => enviado === 1, "que salga el guardado de controladores");
      // Simula la salida autorizada mientras el guardado está en vuelo.
      pendiente = null; location.hash = "#estado";
      await until(() => $("#app").dataset.pantalla === "estado" && !$(".cargando") && $("#app").children.length, "que dibuje Estado");
      vig.observe($("#app"), {childList: true});
      liberar();
      await sleep(300);
      assert(cargas.length === 0, "al volver el guardado se redibujó la pantalla nueva (" + cargas.length + " carga)");
      assert($("#app").dataset.pantalla === "estado", "el guardado sacó de Estado");
    } finally { vig.disconnect(); window.fetch = f0; }
  });

  await test("explicit-source: un control activo exige elegir fuente y acepta borrador apagado", async () => {
    const v = validator(), c = {id: "source-check", name: "", variable: "rh", enabled: true,
      source: {op: "single", points: []}, targets: [], band: 5,
      outputs: [{role: "deshumidificador", direction: "lowers"}], pulse_s: 5, wait_s: 120};
    const form = controllerForm(c, [], [{point: "sht-a", vars: ["rh"], live: true},
      {point: "sht-b", vars: ["rh"], live: true}], v);
    const save = v.guard(h("button", {}, "Guardar fuente")), box = h("div", {}, form.el, save);
    document.body.append(box);
    try {
      v.refresh(); assert(save.disabled, "dejó guardar un control activo sin fuente");
      const cb = box.querySelector('[data-punto="sht-b"] input'); cb.click(); v.refresh();
      assert(!save.disabled, "no habilitó guardar tras elegir SHT B");
      assert(form.collect().source.points.join(",") === "sht-b", "mezcló SHT A implícitamente");
      cb.click();
      const activo = box.querySelector('input[aria-label="Control automático"]');
      activo.click(); v.refresh(); assert(!save.disabled, "no conservó borrador apagado sin fuente");
      activo.click(); v.refresh(); assert(save.disabled, "activó sin elegir fuente");
    } finally { box.remove(); }
  });

  await test("diseño C: barra fija de Control, Fases, Reglas, Ajustes y virtuales sólo con cambios; ACK conserva B y evita doble POST", () => conDiseno(async (fx) => {
    for (const pantalla of ["controladores", "fases", "reglas", "ajustes", "dispositivos"]) {
      await abrir(pantalla);
      const barra = $(".barra-guardar"), boton = guardarPantalla();
      assert(barra.hidden && getComputedStyle(barra).position === "fixed", pantalla + ": barra visible limpia o no fija");
      const input = pantalla === "dispositivos" ? $("details.virtual input[type=text]", tarjeta("Sensores virtuales")) : pantalla === "controladores" ? campo(control("control-diseno"), "Nombre (opcional)") :
        pantalla === "fases" ? campo($("#app details.fase[open]"), "Horas de luz") :
        pantalla === "reglas" ? campo(tarjeta("Prueba de diseño"), "Nombre") : campo(tarjeta("Sala"), "Nombre");
      const base = input.value, a = pantalla === "fases" ? "17" : "borrador_a", b = pantalla === "fases" ? "16" : "borrador_b";
      await escribir(input, a);
      assert(!barra.hidden && visible(boton), pantalla + ": no mostró Guardar cambios");
      await escribir(input, base); assert(barra.hidden, pantalla + ": no se ocultó al revertir");
      await escribir(input, a);
      let resolver;
      const inicio = fx.llamadas.length;
      fx.interceptar = (path) => ["controllers", "phases", "rules", "room", "virtuals"].includes(path) ? new Promise((r) => { resolver = () => r(fx.json({ok: true})); }) : null;
      boton.click(); boton.click();
      await until(() => resolver, pantalla + ": POST pendiente");
      assert(boton.disabled && fx.llamadas.length === inicio + 1, pantalla + ": doble envío o botón habilitado");
      await escribir(input, b);
      assert(boton.disabled && boton.getAttribute("aria-busy") === "true", pantalla + ": validar B habilitó Guardar durante el POST");
      resolver(); fx.interceptar = null;
      await until(() => !boton.disabled, pantalla + ": ACK");
      assert(input.isConnected && input.value === b && !barra.hidden && pendiente(), pantalla + ": ACK de A borró B");
      await escribir(input, a); assert(barra.hidden && !pendiente(), pantalla + ": A no quedó como base aceptada");
    }
  }));

  await test("diseño C: aire en Equipos conserva modo, temperatura, duración y Deshacer", () => conDiseno(async (fx) => {
    await abrir("dispositivos");
    let row = salidaDeEquipo("clima1/clima"); abrirDuracion(row);
    const sinPlazo = $("details.campos-manual input[type=checkbox]", row);
    assert(sinPlazo.checked, "el manual del aire no arranca sin plazo");
    sinPlazo.checked = false; sinPlazo.dispatchEvent(new Event("change", {bubbles: true}));
    await escribir(campo(row, "Minutos"), "10");
    await clic(selectorDe(row, "ON"));
    assert(fx.llamadas[0].body.mode === "cool" && fx.llamadas[0].body.temp === 24 && fx.llamadas[0].body.minutes === 10, "ON no conservó los campos del aire");
    row = salidaDeEquipo("clima1/clima"); abrirDuracion(row);
    await elegir(campo(row, "Modo"), "heat"); await escribir(campo(row, "Temperatura °C"), "28");
    await clic(selectorDe(row, "ON"));
    assert(fx.llamadas[1].body.mode === "heat" && fx.llamadas[1].body.temp === 28, "no mandó calor/28\u00a0°C");
    await clic($(".toast[data-order='clima1/clima'] button"));
    const restaurada = fx.llamadas[2].body;
    assert(restaurada.mode === "cool" && restaurada.temp === 24 && restaurada.minutes > 9 && restaurada.minutes <= 10, "Deshacer no restauró el aire anterior");
  }));

  await test("diseño C: manual activo de Control usa el mismo selector y refrescarlo conserva el borrador del controlador", () => conDiseno(async (fx) => {
    Object.assign(fx.data.state.outputs[0], {manual: true, manual_cmd: {on: true}, on: true, observed: false, manual_remaining_s: 120,
      duty_24h: {day: {pct: 35, covered_s: 3600}, night: {pct: 60, covered_s: 7200}}});
    await abrir("controladores");
    const banda = campo(control("control-diseno"), "Banda total (puntos)");
    await escribir(banda, "7");
    const row = $(".manual-activa[data-key='clima1/rele']");
    assert($$(".selector-salida button", row).map((b) => b.dataset.modo).join("|") === "ON|AUTO|OFF", "falta el mismo selector en Control");
    assert(/Pedido\s*Prender.*Último reporte\s*Apagad[oa]/s.test($(".manual-datos", row).textContent), "se mezcló el pedido con lo reportado");
    const barras = $$('[data-uso-24h] [role=progressbar]', row);
    assert(barras.map((b) => b.getAttribute("aria-valuenow")).join() === "35,60", "faltan las barras de uso de día y noche");
    assert(selectorDe(row, "AUTO").textContent === "AUTO", "el botón no dice qué hace");
    await clic(selectorDe(row, "AUTO"));
    assert(!$(".manual-activa[data-key='clima1/rele']") && fx.llamadas.at(-1).path === "auto", "manual no se refrescó");
    assert(banda.isConnected && banda.value === "7" && !$(".barra-guardar").hidden, "la orden borró la edición del controlador");
  }));

  // Pantalla Control: sub-pestañas Ambiente · Reglas · Atajos · Tareas, rutas viejas que redirigen, memoria y menú.
  await test("control: #control/reglas dibuja las 4 sub-pestañas como tablist y marca Reglas", async () => {
    await abrir("control/reglas");
    const tabs = $$('[role="tab"]'), nombres = tabs.map((t) => t.textContent.trim()).join("|");
    assert($('[role="tablist"]') && nombres === "Ambiente|Reglas|Atajos|Tareas", "sub-pestañas: " + nombres);
    assert($('[role="tab"][aria-selected="true"]')?.textContent.trim() === "Reglas", "no marca Reglas");
    assert(tabs.every((t) => t.getBoundingClientRect().height >= 44), "un área táctil queda debajo de 44 px");
  });
  await test("control: las rutas viejas #reglas, #atajos y #controladores redirigen a su sub-pestaña", async () => {
    for (const [vieja, nueva] of [["reglas", "control/reglas"], ["atajos", "control/atajos"], ["controladores", "control/ambiente"]]) {
      await abrir(vieja);
      assert(location.hash === "#" + nueva, "#" + vieja + " quedó en " + location.hash);
      assert($('[role="tab"][aria-selected="true"]'), "#" + vieja + " no dibujó la sub-pestaña");
    }
  });
  await test("control: #control abre la última sub-pestaña usada en este dispositivo", async () => {
    await abrir("control/atajos");
    await abrir("control");
    assert(location.hash === "#control/atajos", "#control quedó en " + location.hash);
    assert($('[role="tab"][aria-selected="true"]')?.textContent.trim() === "Atajos", "no abrió Atajos");
    await abrir("control/ambiente");
  });
  await test("control: la barra de abajo es Estado · Control · Gráficos · Más y Más lista el resto de los destinos", async () => {
    await abrir("estado", true);
    const barra = $$("#atajos > *").map((x) => x.textContent.trim()).join("|");
    assert(barra === "Estado|Control|Gráficos|Más", "barra: " + barra);
    assert($('#atajos a[href="#control"]'), "Control no apunta a #control");
    $("#menu").click(); await sleep(60);
    const enMas = $$("#nav a").map((a) => a.textContent.trim()).join("|");
    $("#menu").click(); await sleep(60);
    assert(enMas === "Riego|Cámara|Fases|Luces|Aire|Equipos|Ajustes", "Más: " + enMas);
  });
  await test("control: las flechas izquierda y derecha pasan entre sub-pestañas y dejan el foco en la nueva", async () => {
    await abrir("control/ambiente");
    const actual = $('[role="tab"][aria-selected="true"]');
    actual.focus();
    actual.dispatchEvent(new KeyboardEvent("keydown", {key: "ArrowRight", bubbles: true}));
    await until(() => location.hash === "#control/reglas", "la flecha no pasó a Reglas");
    await until(() => document.activeElement?.textContent.trim() === "Reglas", "el foco no quedó en Reglas");
    assert(document.activeElement.getAttribute("role") === "tab", "el foco no quedó en una sub-pestaña");
  });
  await test("control: #control/reglas/<id> resalta esa regla en la lista", async () => {
    await conReglas([REGLA], async () => {
      await abrir("control/reglas/prueba");
      await until(() => $('#app [data-regla="prueba"].resaltado'), "la regla prueba no quedó resaltada");
      assert($$("#app .resaltado").length === 1, "resaltó más de un ítem: " + $$("#app .resaltado").length);
    });
  });
  await test("control: cambiar de sub-pestaña con cambios sin guardar pide confirmar y no cambia la vista", async () => {
    await abrir("control/reglas");
    pendiente = () => true;
    location.hash = "#control/atajos"; await sleep(120);
    assert($(".aviso-salida"), "no pidió confirmar");
    assert(location.hash === "#control/reglas", "cambió a " + location.hash);
    $(".aviso-salida")?.remove(); pendiente = null;
  });

  // ---- H4 ambiente: línea «toca:», subtítulo, y ⚠ sólo entre dos ambientes sobre la misma salida ----
  const enlacesAmbiente = [{entity: "switch/Relé", key: "clima1/rele", role: "deshumidificador"}, {entity: "switch/Extractor", key: "clima1/extractor", role: "extractor"}];
  const devicesAmbiente = {devices: [{id: "clima1", kind: "clima", driver: "esphome", host: "192.0.2.1", status: "ok", links: enlacesAmbiente}]};
  const salidasAmbiente = (fx) => {
    const base = fx.outputs[0];
    fx.outputs = [{...base, key: "clima1/rele", on: false, manual: false}, {...base, key: "clima1/extractor", on: false, manual: false}];
  };
  const controlAmbiente = (id, variable, role, direction, extra = {}) => ({id, name: id, variable, enabled: true, band: 5,
    source: {op: "single", points: ["clima1/clima"]}, targets: [], outputs: [{role, direction}], pulse_s: 5, wait_s: 120, ...extra});

  await test("ambiente: la tarjeta nombra una sola vez al equipo que maneja, y cómo actúa queda en el editor", async () => {
    const hr = controlAmbiente("hr", "rh", "deshumidificador", "lowers");
    // Sin objetivo no hay frase: «Maneja» es lo único que nombra al equipo y queda a la vista.
    await conEstado(salidasAmbiente, async () => {
      const card = $('[data-control="hr"]');
      const toca = $(".ambiente-toca", card), frase = $(".frase-banda", card).textContent;
      assert(frase === "" && toca && toca.textContent === "Maneja Deshumidificador" && !toca.hidden, "sin objetivo, «Maneja» tiene que nombrar al equipo: " + frase + " | " + (toca && toca.textContent));
      assert(!$(".ambiente-sub", card), "volvió el subtítulo que repetía el resumen");
      assert(!$(".ambiente-aviso:not([hidden])", card), "avisa un control que no comparte salida");
    }, "controladores", {devices: devicesAmbiente, controllers: {controllers: [hr]}});
    // Con el objetivo de la fase todo anda: la explicación queda en el editor y la tarjeta nombra al equipo una sola vez.
    await conEstado((fx) => { salidasAmbiente(fx); fx.phase = "prueba"; fx.light.state = "on"; }, async () => {
      const card = $('[data-control="hr"]');
      const toca = $(".ambiente-toca", card), frase = $(".frase-banda", card).textContent;
      assert(/^El deshumidificador prende /.test(frase), "la frase no nombra al equipo: " + frase);
      assert(!visible($(".frase-banda", card)) && visible(toca) && toca.textContent === "Maneja Deshumidificador", "la tarjeta repite al equipo o no lo nombra: " + (toca && toca.textContent));
    }, "controladores", {devices: devicesAmbiente, controllers: {controllers: [hr]}, phases: {phases: [{name: "prueba", day: {rh: 60}, night: {rh: 60}}]}});
  });

  // Un rol sin salida asignada no se anuncia como que prende: avisa qué falta en Equipos y, sin otro sentido, sólo vigila.
  const humSinSalida = (points) => controlAmbiente("hr", "rh", "humidificador", "raises", {source: {op: "single", points}});
  const faltaHum = "Falta asignar el humidificador. Mientras tanto sólo vigila: en objetivo entre 57,5 % y 62,5 %. Asignar en Equipos";
  const estadoPrueba = (fx) => { salidasAmbiente(fx); fx.phase = "prueba"; fx.light.state = "on"; };
  const faseRh60 = {phases: [{name: "prueba", day: {rh: 60}, night: {rh: 60}}]};

  await test("ambiente: cero sensores o sensor sin actuador: el rol sin salida no dice que prende y el aviso enlaza a Equipos", async () => {
    for (const [etiqueta, points] of [["cero sensores", []], ["sensor sin actuador", ["clima1/clima"]]]) {
      await conEstado(estadoPrueba, async () => {
        const frase = $(".frase-banda", $('[data-control="hr"]'));
        assert(frase.textContent === faltaHum, etiqueta + ": " + frase.textContent);
        const enlace = $("a", frase);
        assert(enlace && enlace.getAttribute("href") === "#dispositivos" && enlace.textContent === "Asignar en Equipos", etiqueta + ": falta el enlace a Equipos");
      }, "controladores", {devices: devicesAmbiente, controllers: {controllers: [humSinSalida(points)]}, phases: faseRh60});
    }
  });

  await test("ambiente: el ejemplo de Banda total no anuncia un rol sin asignar", async () => {
    const ejemplo = (card) => $(".ejemplo-diferencia", card);
    await conEstado(estadoPrueba, async () => {
      const card = $('[data-control="hr"]');
      const ej = ejemplo(card);
      assert(ej && ej.hidden && !/arranca/.test(ej.textContent), "el ejemplo anuncia el humidificador sin asignar: " + (ej && ej.textContent));
      assert($(".frase-banda", card).textContent === faltaHum, "la frase dejó de avisar la asignación: " + $(".frase-banda", card).textContent);
    }, "controladores", {devices: devicesAmbiente, controllers: {controllers: [humSinSalida(["clima1/clima"])]}, phases: faseRh60});
    const ambos = controlAmbiente("hr", "rh", "humidificador", "raises", {outputs: [{role: "deshumidificador", direction: "lowers"}, {role: "humidificador", direction: "raises"}]});
    await conEstado(estadoPrueba, async () => {
      const card = $('[data-control="hr"]');
      const ej = ejemplo(card);
      assert(ej && !ej.hidden && /el deshumidificador arranca/.test(ej.textContent), "el ejemplo perdió el rol asignado: " + (ej && ej.textContent));
      assert(ej && !/el humidificador arranca/.test(ej.textContent), "el ejemplo anuncia el humidificador sin asignar: " + ej.textContent);
      const frase = $(".frase-banda", card).textContent;
      assert(/El deshumidificador prende /.test(frase) && /Falta asignar el humidificador[.]/.test(frase), "la frase no separa el rol asignado del que falta: " + frase);
    }, "controladores", {devices: devicesAmbiente, controllers: {controllers: [ambos]}, phases: faseRh60});
  });

  await test("ambiente: Falta asignar sale aunque falte el objetivo", async () => {
    const faseSinRh = {active: "prueba", phases: [{name: "prueba", day: {temp: 24}, night: {temp: 18}}]};
    await conEstado(estadoPrueba, async () => {
      const card = $('[data-control="hr"]');
      const frase = $(".frase-banda", card);
      assert(frase.textContent === "Falta asignar el humidificador. Asignar en Equipos", "sin objetivo: " + frase.textContent);
      const enlace = $("a", frase);
      assert(enlace && enlace.getAttribute("href") === "#dispositivos" && enlace.textContent === "Asignar en Equipos", "falta el enlace a Equipos: " + frase.innerHTML);
      const ej = $(".ejemplo-diferencia", card);
      assert(ej && ej.hidden && !/arranca/.test(ej.textContent), "el ejemplo anuncia un rol sin objetivo: " + (ej && ej.textContent));
      assert(!/arranca|prende/.test(frase.textContent), "sin objetivo dice que el rol actúa: " + frase.textContent);
    }, "controladores", {devices: devicesAmbiente, controllers: {controllers: [humSinSalida(["clima1/clima"])]}, phases: faseSinRh});
  });

  await test("ambiente: un rol asignado dice que prende, aunque su nodo esté mudo o el equipo esté operativo", async () => {
    const deshum = controlAmbiente("hr", "rh", "deshumidificador", "lowers");
    const mudo = (fx) => { estadoPrueba(fx); fx.devices = {...(fx.devices || {}), silent: ["clima1"]}; };
    for (const [etiqueta, mod] of [["nodo mudo", mudo], ["equipo operativo", estadoPrueba]]) {
      await conEstado(mod, async () => {
        const frase = $(".frase-banda", $('[data-control="hr"]')).textContent;
        assert(/^El deshumidificador prende arriba de 62,5 % y para al bajar a 57,5 %\.$/.test(frase), etiqueta + ": " + frase);
      }, "controladores", {devices: devicesAmbiente, controllers: {controllers: [deshum]}, phases: faseRh60});
    }
  });

  await test("ambiente: dos controles sobre la misma salida avisan los dos; uno sobre otra salida no avisa", async () => {
    const hr = controlAmbiente("hr", "rh", "deshumidificador", "raises");
    const temp = controlAmbiente("temp", "vpd", "deshumidificador", "raises");
    const vent = controlAmbiente("vent", "temp", "extractor", "lowers");
    await conEstado(salidasAmbiente, async () => {
      const aviso = (id) => $(`[data-control="${id}"] .ambiente-aviso:not([hidden])`);
      assert(aviso("hr") && aviso("temp"), "falta el ⚠ en los dos controles que comparten Deshumidificador");
      // Sin triángulo ni «Comparte»: el aviso dice la salida compartida y con quién.
      assert(/^Deshumidificador prende si lo pide éste o /.test(aviso("hr").textContent), "el aviso no nombra la salida compartida: " + aviso("hr").textContent);
      assert(!aviso("vent"), "avisa un control que no comparte salida con otro");
    }, "controladores", {devices: devicesAmbiente, controllers: {controllers: [hr, temp, vent]}});
  });

  await test("ambiente: sin lectura de su fuente lleva el triángulo rojo junto al título; en banda no", async () => {
    const hr = controlAmbiente("hr", "rh", "deshumidificador", "raises");
    const marca = () => $('[data-control="hr"] .control-titulo > .marca-problema');
    await conEstado((fx) => { salidasAmbiente(fx); fx.controllers = [{id: "hr", variable: "rh", active: false, why: "no_data", no_data: true}]; }, async () => {
      assert(marca() && !marca().hidden && marca().getAttribute("aria-label") === "Sin lectura del sensor: no regula", "sin lectura: " + (marca() && marca().outerHTML));
    }, "controladores", {devices: devicesAmbiente, controllers: {controllers: [hr]}});
    await conEstado((fx) => { salidasAmbiente(fx); fx.controllers = [{id: "hr", variable: "rh", active: true, why: "in_band", no_data: false, value: 55, target: 60}]; }, async () => {
      assert(marca() && marca().hidden, "triángulo en banda");
    }, "controladores", {devices: devicesAmbiente, controllers: {controllers: [hr]}});
  });

  await test("ambiente: un control sin otro ambiente sobre su salida no avisa aunque una regla use esa salida", async () => {
    const hr = controlAmbiente("hr", "rh", "deshumidificador", "raises");
    await conEstado((fx) => { salidasAmbiente(fx); fx.shortcut = {active: true, id: "todo", actions: [{output: "clima1/rele", state: "on"}]}; }, async () => {
      assert(!$(`[data-control="hr"] .ambiente-aviso:not([hidden])`), "avisa por un atajo o una regla: eso es prioridad, no aviso");
    }, "controladores", {devices: devicesAmbiente, controllers: {controllers: [hr]}});
  });

  // ---- Control (rework visual): casillas de puntos, ambientes en .lista, cabecera con el chip a la derecha ----
  await test("control: las casillas del selector de puntos no son interruptores", async () => {
    await abrir("controladores");
    const casillas = $$("label.chk[data-punto] input");
    assert(casillas.length > 0, "no hay casillas de puntos");
    const switches = casillas.filter((i) => i.getAttribute("role") === "switch").map((i) => i.closest("label").dataset.punto);
    assert(!switches.length, "casillas con role=switch: " + switches.join(", "));
    assert(casillas.every((i) => i.classList.contains("casilla")), "falta la clase casilla en el selector de puntos");
  });

  await test("control: los ambientes van juntos, en su orden, y el alta queda debajo", async () => {
    await abrir("controladores");
    const lista = $("#app > .ambientes");
    assert(lista, "no hay un bloque con los ambientes");
    const enLista = $$(".card[data-control]", lista).map((c) => c.dataset.control);
    const todos = $$("#app .card[data-control]").map((c) => c.dataset.control);
    assert(enLista.length && enLista.join() === todos.join(), "la lista tiene " + enLista.join() + " y los ambientes son " + todos.join());
    assert(!lista.querySelector(".alta-editor"), "el alta quedó dentro de la lista");
    assert(lista.nextElementSibling === $("#app > .alta-editor"), "el alta no quedó debajo de los ambientes");
  });

  await test("control: un solo ambiente va en el mismo bloque", async () => {
    const hr = controlAmbiente("hr", "rh", "deshumidificador", "raises");
    await conEstado(salidasAmbiente, async () => {
      const filas = $$("#app > .ambientes > .card[data-control]");
      assert(filas.length === 1 && filas[0].dataset.control === "hr", "con un ambiente, el bloque tiene " + filas.length);
    }, "controladores", {devices: devicesAmbiente, controllers: {controllers: [hr]}});
  });

  await test("control: sin ambientes no se dibuja el bloque vacío, sólo el alta", async () => {
    await conEstado(salidasAmbiente, async () => {
      assert(!$("#app > .ambientes"), "dibuja el bloque sin ambientes");
      assert($("#app > .alta-editor"), "falta el alta con cero ambientes");
    }, "controladores", {devices: devicesAmbiente, controllers: {controllers: []}});
  });

  await test("control: en la cabecera el nombre va a la izquierda y el estado se lee debajo", async () => {
    const hr = controlAmbiente("hr", "rh", "deshumidificador", "raises", {enabled: false});
    await conEstado(salidasAmbiente, async () => {
      const card = $('[data-control="hr"]');
      const titulo = $("h2", card), chip = $(".estado-control", card);
      assert(chip && !chip.hidden, "la cabecera no muestra el chip de estado");
      const cabecera = titulo.closest(".control-cabecera");
      const interruptor = $(".control-interruptor", cabecera);
      assert(visible(interruptor), "la cabecera perdió el interruptor");
      assert(Math.abs(interruptor.getBoundingClientRect().right - cabecera.getBoundingClientRect().right) < 2, "el interruptor no queda a la derecha");
      assert(chip.getBoundingClientRect().top >= titulo.getBoundingClientRect().bottom, "el estado queda encima del nombre");
    }, "controladores", {devices: devicesAmbiente, controllers: {controllers: [hr]}});
  });

  await test("control: sin salidas manuales no se dibuja la tarjeta Manuales", async () => {
    await conEstado(salidasAmbiente, async () => {
      assert(!$(".card.manuales"), "dibuja la tarjeta Manuales sin salidas manuales");
    }, "controladores", {devices: devicesAmbiente, controllers: {controllers: []}});
  });

  await test("control: el editor va en orden (mira, objetivo y banda, fuente, salidas, cuándo prende) y el objetivo vigente dice de dónde viene", async () => {
    await abrir("controladores");
    const c = control("hr");
    const orden = [campo(c, "Nombre (opcional)"), campo(c, "Mira"), campo(c, "Objetivo"), campo(c, "Banda total (puntos)"),
      campo(c, "Fuente de medición: elegir los puntos físicos o virtuales"), $(".combinar-puntos", c),
      $$("h3", c).find((x) => x.textContent === "Salidas"), $(".frase-banda-editor", c)];
    assert(orden.every(Boolean), "falta una parte del editor: " + orden.map((x) => !!x).join(","));
    assert(orden.every((x, i) => i === 0 || orden[i - 1].compareDocumentPosition(x) & Node.DOCUMENT_POSITION_FOLLOWING), "el editor no va en orden");
    const objetivo = campo(c, "Objetivo"), origen = $(".objetivo-origen", c);
    assert(objetivo.closest(".grid2") === campo(c, "Banda total (puntos)").closest(".grid2"), "el objetivo no está al lado de la banda");
    assert(/^(Propio de este ambiente|De la fase) · .+, (día|noche)$/.test(origen.textContent), "no dice de dónde viene el objetivo: " + origen.textContent);
    await escribir(objetivo, 55);
    assert(/arriba de 57,5\u00a0% y para al bajar a 52,5\u00a0%/.test($(".frase-banda-editor", c).textContent), "la frase del editor no sigue al objetivo: " + $(".frase-banda-editor", c).textContent);
    assert(origen.textContent.startsWith("Propio de este ambiente"), "escrito, el objetivo no dice que es propio");
    assert($$(".targets input", c).some((i) => i.value === "55"), "el objetivo vigente no quedó en la tabla de objetivos");
    await escribir(objetivo, "");
    assert(origen.textContent.startsWith("De la fase") || origen.textContent.startsWith("La fase no trae"), "vacío, el objetivo no vuelve a la fase: " + origen.textContent);
    pendiente = null;
  });

  await test("control: «Cómo se combinan los puntos» va plegado con un punto y se despliega solo con dos", async () => {
    await abrir("controladores");
    const c = control("hr"), combinar = $(".combinar-puntos", c);
    assert(combinar && !combinar.open, "con un punto, la cuenta entre sensores ya está desplegada");
    const otro = $$("label.chk[data-punto]", c).find((l) => !l.querySelector("input").checked);
    assert(otro, "no hay otro punto para marcar");
    otro.querySelector("input").click();  // un toque real: el change burbujea hasta el selector
    assert(combinar.open, "con dos puntos, la cuenta entre sensores sigue plegada");
    pendiente = null;
  });

  await test("ayudas: la de la banda enlaza al sitio, y tocar el enlace no cierra la ayuda", async () => {
    await abrir("controladores");
    const c = control("hr");
    const label = $$("label", c).find((l) => l.firstChild?.textContent.startsWith("Banda total"));
    const wrap = $(".help-wrap", label), enlace = $("a.ayuda-sitio", wrap);
    assert(enlace && enlace.href === SITIO + "guias/recorrido-humedad.html#3-probalo-antes-de-comprar" && enlace.target === "_blank", "la ayuda de la banda no enlaza al recorrido: " + enlace?.href);
    $("button.help", wrap).focus();
    enlace.focus();
    assert(wrap.classList.contains("abierta"), "pasar el foco al enlace cerró la ayuda");
    enlace.blur();
  });

  await test("alta: Agregar cuenta como cambio y Cancelar quita sólo ese ambiente", async () => {
    await abrir("controladores", true);
    const summary = altaParaTest("Agregar ambiente"), alta = summary.parentElement;
    assert(!alta.open && !$(":scope > .card", alta) && $(".barra-guardar").hidden, "el borrador nació antes de abrir");
    const nombre = campo(control("hr"), "Nombre (opcional)"), base = nombre.value;
    const editado = base === "queda" ? "queda2" : "queda";
    try {
      await escribir(nombre, editado);
      assert(!$(".barra-guardar").hidden, "editar el otro ambiente no mostró la barra");
      await agregarParaTest("Agregar ambiente");
      assert($(":scope > .card", alta) && !$(".barra-guardar").hidden, "Agregar no creó un borrador o no contó como cambio");
      await clic($("[data-cancelar-borrador]", alta));
      assert(!$(":scope > .card", alta), "Cancelar dejó el borrador");
      assert($$("#app .card[data-control]").filter((c) => c.dataset.control !== "hr").every((c) => !alta.contains(c)), "Cancelar duplicó un ambiente");
      assert(campo(control("hr"), "Nombre (opcional)").value === editado, "Cancelar pisó la otra edición");
      assert(!$(".barra-guardar").hidden, "Cancelar movió la foto: el otro cambio dejó de contar");
      await escribir(campo(control("hr"), "Nombre (opcional)"), base);
      assert($(".barra-guardar").hidden, "al deshacer la otra edición la barra siguió visible");
    } finally {
      const n = campo(control("hr"), "Nombre (opcional)");
      if (n && n.value !== base) { n.value = base; n.dispatchEvent(new Event("input", {bubbles: true})); }
      pendiente = null;
    }
  });

  await test("fuentes: se filtran por la magnitud y una incompatible guardada se marca", async () => {
    const v = validator();
    const pts = [
      {point: "clima", vars: ["temp", "rh"], live: true},
      {point: "solo-lux", vars: ["lux"], live: true},
      {point: "otra-lux", vars: ["lux"], live: true},
      {point: "solo-co2", vars: ["co2"], live: true},
      {point: "solo-temp", vars: ["temp"], live: true},
      {point: "virtual-vacio", vars: [], live: false, virtual: true}];
    const c = {id: "f14", name: "", variable: "rh", enabled: true, source: {op: "single", points: ["solo-lux"]},
      targets: [], band: 5, outputs: [], pulse_s: 5, wait_s: 120};
    const form = controllerForm(c, [], pts, v);
    const save = v.guard(h("button", {}, "Guardar")), box = h("div", {}, form.el, save);
    const libre = pointPicker(pts, [], "");
    document.body.append(box, libre.el);
    try {
      v.refresh();
      const fila = (p) => box.querySelector('[data-punto="' + p + '"]');
      assert(!libre.el.querySelector('[data-punto="solo-lux"]').hidden, "sin filtro, un virtual deja de ver lux");
      assert(fila("solo-lux") && !fila("solo-lux").hidden && fila("solo-lux").dataset.incompatible === "1" && /no corresponde/.test(fila("solo-lux").textContent), "la lux elegida no se marca");
      assert(fila("solo-lux").childNodes[1].textContent && !/no corresponde/.test(fila("solo-lux").childNodes[1].textContent), "la marca pisó el nombre");
      assert(fila("solo-co2").hidden && fila("solo-temp").hidden && fila("otra-lux").hidden, "humedad muestra fuentes de otra magnitud");
      assert(!fila("clima").hidden && !fila("virtual-vacio").hidden, "oculta una fuente de humedad");
      assert(!save.disabled && form.collect().source.points.includes("solo-lux"), "la lux marcada se sacó o trabó el Guardar");
      await elegir(campo(form.el, "Mira"), "vpd");
      assert(!fila("clima").hidden && !fila("solo-temp").hidden && !fila("virtual-vacio").hidden && fila("solo-co2").hidden && fila("otra-lux").hidden, "VPD no ofrece temperatura o humedad: " + [...box.querySelectorAll("[data-punto]")].map((l) => l.dataset.punto + (l.hidden ? " oculto" : "")).join(", "));
      assert(!fila("solo-lux").hidden && fila("solo-lux").dataset.incompatible === "1", "cambiar a VPD soltó la lux");
      await elegir(campo(form.el, "Mira"), "temp");
      assert(!fila("solo-temp").hidden && !fila("clima").hidden && fila("solo-co2").hidden && fila("otra-lux").hidden, "cambiar a temperatura no actualizó las fuentes");
      fila("solo-lux").querySelector("input").click();
      assert(fila("solo-lux").hidden && !form.collect().source.points.includes("solo-lux"), "destildar la incompatible la deja elegida");
    } finally { box.remove(); libre.el.remove(); }
  });

  await test("editar un ambiente bloquea el interruptor vecino y un fallo marca la última lectura", () => conDiseno(async (fx) => {
    fx.data.controllers.controllers.push({...fx.data.controllers.controllers[0], id: "segundo-ambiente"});
    fx.data.state.time = {...fx.data.state.time, valid: true, local: "2026-11-10 09:20:30"};
    let falla = false;
    fx.leer = async (ruta) => ruta === "state" && falla ? fx.json({error: "sin conexión"}, 503) : null;
    await abrir("control");
    const editor = $('[data-control="control-diseno"] details.editor');
    const vecino = $('[data-control="segundo-ambiente"] .control-interruptor input');
    editor.open = true;
    await until(() => vecino.disabled, "el interruptor de otro ambiente queda bloqueado");
    editor.open = false;
    await until(() => !vecino.disabled, "el interruptor vuelve al cerrar");
    falla = true;
    await until(() => visible($("[data-control-stale]")), "el aviso de lectura vieja", 7000);
    assert(/Última lectura.*09:20:30/.test($("[data-control-stale]").textContent), "no informa qué lectura queda visible");
    falla = false;
    await until(() => $("[data-control-stale]").hidden, "el aviso se retira con una lectura nueva", 7000);
  }));
