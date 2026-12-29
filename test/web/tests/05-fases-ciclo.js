// Fases del ciclo: pantalla de fases y pasadas.


  await test("extra-datos: ciclo histórico conserva el horario guardado y deja desconocido el tramo anterior", async () => {
    const contexts = [{at: 0, utc_offset_s: 0, phase: {name: "vege", lights_on: "00:02", light_minutes: 2}, controllers: []}];
    const pintar = (ctx, from, to) => {
      const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
      graficosApp.utilidades.dibujarFondoCiclo(svg, graficosApp.utilidades.cicloDeContextos(ctx, {from, to}), (t) => t, 0, to - from, 100);
      return svg;
    };
    const svg = pintar(contexts, 60, 300);
    assert($$(".fondo-ciclo-dia", svg).length === 1 && $$(".fondo-ciclo-noche", svg).length === 2 && $$(".cambio-ciclo", svg).length === 2, "no conservó día/noche del snapshot de vege");
    assert(Math.abs(Number($(".fondo-ciclo-dia", svg).getAttribute("width")) - 120) < 0.2, "el tramo diurno no ocupa sus 120 segundos");
    const unknown = pintar([{...contexts[0], at: 180}], 60, 300);
    assert($(".fondo-ciclo-incierto", unknown) && !/NaN|Infinity/.test(unknown.outerHTML), "inventó contexto antes del primer snapshot");
  });

  await test("fases: se llaman por su nombre (Vegetativo, Floración, Secado) en Estado, Fases, Control y Reglas", async () => {
    assert(nombreFase("vege") === "Vegetativo" && nombreFase("flora") === "Floración" && nombreFase("secado") === "Secado" && nombreFase("mi fase") === "Mi fase", "nombreFase");
    // Con fase elegida (fecha de inicio); sin fecha Estado dice «Sin elegir» (instalación nueva).
    await conEstado((s) => { s.phase_progress = {...(s.phase_progress || {}), started_on: "2026-11-01", day: 25, week: 4}; }, async () => {
      assert($(".phase-line b").textContent === "Vegetativo", "Estado dice: " + $(".phase-line").textContent);
    }, "estado");
    await abrir("fases");
    for (const n of ["Vegetativo", "Floración", "Secado"]) assert(tarjeta(n), "Fases no tiene la tarjeta " + n);
    await abrir("controladores"); abrirEditores();
    assert(!/\bvege\b/i.test($("#app").innerText) || /Vegetativo/.test($("#app").innerText), "Control sigue diciendo vege");
    assert(/Vegetativo/.test($("#app").innerText), "Control no dice Vegetativo");
    await conReglas([REGLA], async () => {
      await abrir("reglas");
      const fase = $$("label", reglaCard()).filter((x) => x.textContent.toLowerCase().startsWith("fase")).map((x) => x.nextElementSibling)[0];
      const op = [...fase.options].find((o) => o.value === "vege");
      assert(op && op.textContent === "Vegetativo", "la fase en Reglas dice: " + (op && op.textContent));
    });
  });

  await test("diseño: Guardar cambios queda fijo, con área táctil de 48 px y dentro de la pantalla", async () => {
    for (const p of ["fases", "controladores", "reglas", "ajustes", "dispositivos"]) {
      await abrir(p);
      const input = p === "dispositivos" ? $("details.virtual input[type=text]", tarjeta("Sensores virtuales")) : p === "fases" ? campo($("#app details.fase[open]"), "Horas de luz") :
        p === "controladores" ? campo(control("hr"), "Nombre (opcional)") :
        p === "reglas" ? campo($("#app .card[data-regla]"), "Nombre") : campo(tarjeta("Sala"), "Nombre");
      const original = input.value;
      await escribir(input, p === "fases" ? (original === "17" ? "18" : "17") : original + " prueba");
      const barra = $(".barra-guardar"), b = guardarPantalla(), r = b.getBoundingClientRect();
      assert(!barra.hidden && getComputedStyle(barra).position === "fixed" && b.textContent === (p === "fases" ? "Guardar fases" : "Guardar cambios"), p + ": falta la acción fija");
      assert(r.height >= 48 && r.right <= innerWidth - 12 && r.left >= 12, p + ": Guardar cambios no entra o pierde área táctil");
      await escribir(input, original); assert(barra.hidden, p + ": la acción sigue visible sin cambios");
    }
  });

  await test("diseño: una fase o un equipo agregado (que guarda y redibuja) también se resalta al volver", async () => {
    recien = "Floración";
    await abrir("fases");
    assert($(".added") && $("h2", $(".added")).textContent === "Floración", "no resaltó la fase nueva al volver");
    assert(recien === null, "el aviso de resaltar quedó pendiente");
    recien = "clima1";
    await abrir("dispositivos");
    assert($(".added") && $(".added").dataset.deviceId === "clima1", "no resaltó el equipo nuevo al volver");
    recien = "NoExiste";
    await abrir("fases");
    assert(!$(".added") && recien === null, "resaltó algo que no es");
  });

  await test("fases: todas plegadas al entrar con su resumen; Activar espera si hay cambios sin guardar", async () => {
    await abrir("fases", true);
    const dets = $$("#app details.fase");
    assert(dets.length >= 3, dets.length + " fases");
    const activa = dets.find((d) => $(".pill", d) && /Activa/.test($(".cab", d).innerText));
    assert(activa && dets.every((d) => !d.open), "todas deben entrar plegadas");
    assert(visible($("#app [data-abrir-alta-fase]")), "Agregar fase debe estar disponible");
    // El resumen va en tres columnas, rótulo arriba y valor abajo.
    const cols = (d) => $$(".resumen .fase-cols > span", d).map((s) => [s.firstChild.textContent, s.lastChild.textContent]);
    assert(dets.every((d) => { const c = cols(d); return c.slice(0, 3).map((x) => x[0]).join() === "Día,Noche,Luz" && /^(\d\d:\d\d, [\d,]+\u00a0h|sin luz|continua)$/.test(c[2][1]) && c[0][1] && c[1][1]; }), "resúmenes: " + dets.map((d) => JSON.stringify(cols(d))));
    const otra = dets.find((d) => d !== activa), activar = $$("button", otra).find((b) => b.textContent === "Activar");
    assert(activar && !activar.disabled && $(".sin-guardar").hidden, "sin cambios se puede activar");
    assert(!otra.open && !activar.closest("summary") && !visible(activar), "Activar compite con el resumen de la fase plegada");
    assert($(".fase-texto", otra).getBoundingClientRect().width >= 180, "Activar aprieta el resumen a 390 px");
    for (const d of dets) {
      const fl = $("summary > .flecha", d), s = $("summary", d), r = fl && fl.getBoundingClientRect(), rs = s.getBoundingClientRect();
      assert(fl && fl.tagName === "SPAN" && fl.getAttribute("aria-hidden") === "true", "el chevron es una marca, la fila abre la fase");
      assert(fl === s.lastElementChild && rs.height >= 48, "la marca va al final de una fila tocable");
      assert(r.right <= rs.right + 0.5 && Math.abs((r.top + r.bottom) / 2 - (rs.top + rs.bottom) / 2) < 1.5, "chevron fuera de la fila");
    }
    await clic($("summary", otra));
    assert(otra.open && visible(activar) && getComputedStyle($("summary .flecha svg", otra)).transform !== "none", "la fila no abre la fase, no muestra Activar o no rota el chevron");
    await clic($("summary", otra));
    assert(!otra.open, "la fila no vuelve a cerrar");
    await escribir(campo(activa, "Horas de luz"), 17);
    assert(!$(".sin-guardar").hidden && !$(".pill.warn", activa).hidden && /Cambios sin guardar/.test($(".cab", activa).innerText), "no avisa los cambios sin guardar");
    await clic($("summary", otra));
    assert(activar.disabled && visible($(".nota.warn", otra)), "con cambios pendientes Activar tiene que esperar y decir por qué");
    assert(cols(activa)[2][1].endsWith(", 17\u00a0h"), "el resumen no sigue a lo que se edita: " + $(".resumen", activa).textContent);
    await escribir(campo(activa, "Horas de luz"), 18);
    assert($(".sin-guardar").hidden && !activar.disabled, "volver al valor guardado limpia el aviso");
  });

  await test("validación: fase sin nombre se rechaza localmente sin bloquear guardar fases existentes", async () => {
    const before=await get("phases"),f0=window.fetch;let posts=0;
    try {await post("phases", {advanced: false});await abrir("fases");const card=$("#app [data-nueva-fase]"),name=$("input",card),add=$$("button",card).find(b=>b.textContent==="Agregar fase");
      window.fetch=(u,o)=>{if(String(u).endsWith("/cp/api/phases")&&o?.method==="POST")posts++;return f0(u,o);};
      for(const bad of ["","   "]){await escribir(name,bad);await clic(add);assert(posts===0,"fase vacia enviada a API");assert(document.body.textContent.includes("Falta el nombre de la nueva fase"),"falta motivo del nombre");}
      assert(!guardarPantalla().disabled,"nombre nuevo vacio bloquea fases existentes");
      await escribir(name,"fase63");await clic(add);await until(async()=>(await get("phases")).phases.some(p=>p.name==="fase63"),"fase valida guardada");assert(posts===1,"cantidad de altas validas distinta");
    } finally {window.fetch=f0;await post("phases",before);pendiente=null;}
  });

  await test("fases: una fase que el master rechaza no queda como fantasma en el Guardar siguiente", async () => {
    await conFases(async () => {
      await post("phases", {advanced: true});
      const N = (await get("phases")).phases.length, existente = (await get("phases")).phases[0].name;
      for (const nombre of ["", existente]) {
        await abrir("fases");
        const nueva = $("#app [data-nueva-fase]");
        const f0 = window.fetch, pedidos = [];
        window.fetch = (u, o) => { if (String(u).endsWith("/cp/api/phases") && o?.method === "POST") pedidos.push(JSON.parse(o.body)); return f0(u, o); };
        try {
          await escribir($("input[type=text]", nueva), nombre);
          await clic($$("button", nueva).find((b) => b.textContent === "Agregar fase"));
          const enviadosAlAgregar = nombre ? 1 : 0;  // nombre vacio se rechaza localmente; repetido lo rechaza la API
          await until(() => pedidos.length === enviadosAlAgregar, "la cantidad de pedidos de Agregar fase");
          await sleep(150);
          assert((await get("phases")).phases.length === N, "el master aceptó «" + nombre + "»: el caso no es un rechazo");
          // Un cambio en una fase existente permite comprobar el POST tras rechazar el alta.
          const fase = $("#app details.fase"); fase.open = true;
          await escribir(campo(fase, "Horas de luz"), Number(campo(fase, "Horas de luz").value) === 16 ? 17 : 16);
          await clic(guardarPantalla());
          await until(() => pedidos.length === enviadosAlAgregar + 1, "el pedido de Guardar");
          await sleep(150);
          const guardado = pedidos[enviadosAlAgregar];
          assert(guardado.patch === true && guardado.phases.length === 1 && guardado.phases[0].name === existente, "Guardar mandó " + JSON.stringify((guardado.phases || []).map((p) => p.name)) + " en vez de sólo " + existente + " tras rechazar «" + nombre + "»: quedó una fase fantasma");
        } finally { window.fetch = f0; pendiente = null; }
      }
    });
  });

  await test("fases: una tarjeta plegada con un error se abre sola y dice «Con errores»", async () => {
    await abrir("fases");
    const dets = $$("#app details.fase"), otra = dets.find((d) => !d.open);
    otra.open = true; await escribir(campo(otra, "Horas de luz"), 30); otra.open = false;
    await escribir(campo(otra, "Horas de luz"), 31);
    assert(otra.open && !$$(".pill.bad", otra)[0].hidden, "la tarjeta con error tendría que abrirse y marcarlo");
  });

  await test("cambios sin guardar: al salir de un editor sucio pregunta; Seguir editando se queda y Descartar y salir navega", async () => {
    await abrir("fases");
    await escribir(campo($("#app details.fase[open]"), "Horas de luz"), 15);
    location.hash = "#reglas"; await sleep(150);
    assert(location.hash === "#fases" && $(".aviso-salida") && /Hay cambios sin guardar en Fases/.test($(".aviso-salida").innerText), "no frenó la salida: " + location.hash);
    assert($("#seccion").textContent === "Fases" && campo($("#app details.fase[open]"), "Horas de luz").value === "15", "perdió lo editado");
    await clic($$(".aviso-salida button").find((b) => b.textContent === "Seguir editando"));
    assert(!$(".aviso-salida") && location.hash === "#fases", "Seguir editando no se quedó");
    location.hash = "#reglas"; await sleep(150);
    await clic($$(".aviso-salida button").find((b) => b.textContent === "Descartar y salir"));
    await until(() => location.hash === "#control/reglas" && $('[role="tab"][aria-selected="true"]')?.textContent.trim() === "Reglas" && !$(".cargando"), "que llegue a Control › Reglas");
    assert(!$(".aviso-salida") && location.hash === "#control/reglas", "Descartar no navegó");
  });

  await test("pulido: el progreso va en la tarjeta de Estado sólo con datos conocidos", async () => {
    for (const progreso of [{started_on: "2026-09-29", day: 3, week: 1}, {started_on: "2026-09-29", day: null, week: null}, {started_on: null, day: null, week: null}]) {
      await conEstado((s) => { s.phase_progress = progreso; }, async () => {
        // El progreso se muestra en la tarjeta de fase de Estado (Fases ya no tiene Fechas).
        const card = $(".phase-card"), dia = $("[data-fase-avance]", card), sin = $("[data-sin-inicio]", card);
        assert(card, "no hay tarjeta de fase");
        assert(!!dia === Number.isFinite(progreso.day), "avance dice día sin dato o no lo dice con dato: " + (dia && dia.textContent));
        assert(!dia || dia.textContent.includes("día " + progreso.day), "día equivocado: " + dia?.textContent);
        // La semana va siempre en el avance de la fase, también con ciclo.
        assert(!dia || dia.textContent.includes("semana") === Number.isFinite(progreso.week), "semana no coincide: " + dia?.textContent);
        assert(!!sin === (progreso.started_on == null), "sin fecha de inicio no coincide con started_on");
        assert(!/null|undefined|NaN/.test(card.textContent), "inventó progreso: " + card.textContent);
      }, "estado");
    }
  });

  await test("pulido: fases programa y cancela por P5, y Guardar conserva las fechas", async () => {
    const antes = await get("phases"), st = await get("state");
    try {
      await post("phases", {automatic: true});
      const d = new Date(st.time.local.slice(0, 10) + "T12:00:00Z"); d.setUTCDate(d.getUTCDate() + 2);
      const fecha = d.toISOString().slice(0, 10), nombre = antes.phases.find((p) => p.name !== antes.active).name;
      await abrir("fases");
      let av = $("[data-cambio-puntual]"); av.open = true;
      const sel = campo(av, "Próxima fase"), on = campo(av, "Fecha de transición");
      await elegir(sel, nombre); await escribir(on, ddmm(cicloDia(fecha)));
      await clic($$("button", av).find((b) => b.textContent === "Programar transición"));
      await until(async () => (await get("phases")).scheduled?.on === fecha, "la programación");
      await abrir("fases"); av = $("[data-cambio-puntual]"); av.open = true;
      assert(av.innerText.includes(nombreFase(nombre)) && av.innerText.includes(ddmm(cicloDia(fecha))), "no muestra la transición devuelta");
      // El guardado de un cambio real debe conservar las fechas y la transición.
      const fase = $("#app details.fase[open]");
      await escribir(campo(fase, "Horas de luz"), Number(campo(fase, "Horas de luz").value) === 16 ? 17 : 16);
      await clic(guardarPantalla());
      const guardadas = await get("phases");
      assert(guardadas.scheduled.on === fecha && guardadas.phases.every((p) => p.started_on === antes.phases.find((a) => a.name === p.name).started_on), "Guardar perdió fechas o programación");
      await abrir("fases"); av = $("[data-cambio-puntual]"); av.open = true;
      await clic($$("button", av).find((b) => b.textContent === "Cancelar transición"));
      await until(async () => (await get("phases")).scheduled === null, "la cancelación");
    } finally { await post("phases", antes); }
  });

  await test("fases: un cliente anterior puede programar con hora y Ciclo conserva esa hora", async () => {
    const antes = await get("phases"), st = await get("state");
    try {
      await post("phases", {automatic: true});
      const d = new Date(st.time.local.slice(0, 10) + "T12:00:00Z"); d.setUTCDate(d.getUTCDate() + 2);
      const fecha = d.toISOString().slice(0, 10), nombre = antes.phases.find((p) => p.name !== antes.active).name;
      const [, mes, dia] = fecha.split("-");
      const r = await post("phases/schedule", {name: nombre, on: fecha, at: "06:30"});
      assert(r.ok, "la API rechazó la hora de un cliente anterior: " + JSON.stringify(r));
      await until(async () => (await get("phases")).scheduled?.at === "06:30", "la programación con hora");
      await abrir("fases");
      const tarjeta = $("[data-ciclo]");
      assert(tarjeta.innerText.includes("Pasa a " + nombreFase(nombre) + " el " + dia + "/" + mes + " a las 06:30"), "la tarjeta Ciclo no muestra cuándo pasa: " + tarjeta.innerText);
    } finally {
      // POST phases ya no toca la programada: se cancela por su ruta para no dejarla a los tests que siguen.
      await post("phases/schedule", {scheduled: null});
      await post("phases", antes);
    }
  });

  await test("fases: la transición toma el primer día y mes futuro y envía la fecha ISO sin hora", () => conDiseno(async ({data, llamadas}) => {
    data.state.time.local = "2026-12-02T12:00:00";
    data.phases.automatic = true;
    const base = data.phases.phases[0];
    data.phases.phases = ["vege", "flora"].map((name) => ({...structuredClone(base), name}));
    await abrir("fases");
    const av = $("[data-cambio-puntual]"); av.open = true;
    assert(!$("input[type=time]", av) && !/Hora \(opcional\)|Time \(optional\)/.test(av.textContent), "la transición todavía ofrece elegir hora");
    await elegir(campo(av, "Próxima fase"), "flora");
    const fecha = campo(av, "Fecha de transición"), programar = $$("button", av).find((b) => b.textContent === "Programar transición");
    await escribir(fecha, "31/11");
    assert(programar.disabled && fecha.getAttribute("aria-invalid") === "true", "una fecha imposible quedó habilitada");
    await escribir(fecha, "1/12");
    assert($("[data-transicion-explicacion]", av).textContent.includes("01/12/2027"), "no informa el cambio de año");
    await clic($$("button", av).find((b) => b.textContent === "Programar transición"));
    const pedido = llamadas.find((p) => p.path === "phases/schedule");
    assert(pedido && JSON.stringify(pedido.body) === '{"name":"flora","on":"2027-12-01"}', "la web envió una hora: " + JSON.stringify(pedido));
  }));

  await test("fases: explicación sigue fase, fecha y horas editadas sin inventar una rampa de luz", () => conDiseno(async ({data}) => {
    data.state.time.local = "2026-11-02T12:00:00";
    data.phases.automatic = true;
    const base = data.phases.phases[0];
    data.phases.phases = [
      {...structuredClone(base), name: "vege", light_minutes: 1080},
      {...structuredClone(base), name: "flora", lights_on: "08:30", light_minutes: 720},
      {...structuredClone(base), name: "secado", lights_on: "09:15", light_minutes: 0},
      {...structuredClone(base), name: "continua", lights_on: "07:00", light_minutes: 1440}
    ];
    await abrir("fases");
    const av = $("[data-cambio-puntual]"); av.open = true;
    const texto = () => $("[data-transicion-explicacion]", av)?.textContent;
    // Sin fase ni fecha elegidas la explicación queda oculta. Antes decía «Elegí la próxima fase…».
    assert($("[data-transicion-explicacion]", av).hidden, "la explicación se ve sin fase ni fecha elegidas: " + texto());
    await elegir(campo(av, "Próxima fase"), "flora");
    await escribir(campo(av, "Fecha de transición"), "01/12");
    assert(texto() === "El horario de Vegetativo sigue en 18 h de luz por día hasta el 01/12 a las 08:30. Después se aplica el de Floración, con 12 h por día. El cambio es directo, sin ajuste gradual.", "explicación: " + texto());
    await escribir(campo($("details.fase[open]"), "Horas de luz"), 17.5);
    await escribir(campo(tarjeta("Floración"), "Horas de luz"), 11);
    assert(texto().startsWith("Vista previa con cambios sin guardar. ") && texto().includes("17,5 h") && texto().includes("11 h por día"), "no distingue los borradores: " + texto());
    await escribir(campo(tarjeta("Floración"), "Prenden a las"), "07:45");
    assert(texto().includes("01/12 a las 07:45"), "no sigue la referencia diaria editada del destino");
    for (const [nombre, hora, horas] of [["secado", "09:15", 0], ["continua", "07:00", 24]]) {
      await elegir(campo(av, "Próxima fase"), nombre);
      assert(texto().includes("a las " + hora) && texto().includes("con " + horas + " h por día"), "0/24 h inventa un encendido o ignora su referencia: " + texto());
    }
    await escribir(campo(av, "Fecha de transición"), "02/12");
    assert(texto().includes("02/12"), "no sigue la fecha");
    await escribir(campo(av, "Fecha de transición"), "31/02");
    assert(!texto().includes("hasta el"), "promete una transición con fecha inválida");
    data.phases.scheduled = {name: "flora", on: "2099-12-01", at: "10:45"};
    await abrir("fases");
    const explicacion = $("[data-transicion-explicacion]");
    assert(explicacion?.textContent.includes("01/12 a las 10:45"), "la explicación de una programación anterior ignoró su hora explícita");
    await escribir(campo($("details.fase[open]"), "Horas de luz"), 17.5);
    assert(explicacion.textContent.startsWith("Vista previa con cambios sin guardar. "), "presentó un borrador como horario vigente de la programación guardada");
    data.room.light_mode = "sensor";
    await abrir("fases");
    assert($("[data-transicion-explicacion]").textContent.endsWith("En modo sensor, el día y la noche se determinan por la lectura de luz."), "promete horas reales en modo sensor");
    data.state.time.valid = false;
    await abrir("fases");
    const sinReloj = $("[data-transicion-explicacion]");
    assert(sinReloj?.hidden && sinReloj.textContent === "", "sin reloj promete cuándo hará la transición");
  }));

  await test("fases: explicación en inglés usa el destino y la fecha elegidos", async () => {
    const idioma = localStorage.getItem("cp-web:idioma"), fases = await get("phases");
    const actual = fases.phases.find((p) => p.name === fases.active), destino = fases.phases[fases.phases.indexOf(actual) + 1];
    assert(destino, "el fixture necesita una fase posterior");
    const marco = document.createElement("iframe");
    marco.style.cssText = "position:fixed;left:0;top:0;width:1400px;height:1000px;border:0;z-index:99";
    localStorage.setItem("cp-web:idioma", JSON.stringify("en"));
    try {
      await post("phases", {automatic: true});
      marco.src = location.pathname + "#fases"; document.body.append(marco);
      const doc = await until(() => marco.contentDocument?.querySelector("details.fase") && marco.contentDocument, "Fases en inglés");
      const av = $("[data-cambio-puntual]", doc); av.open = true;
      const sel = campo(av, "Next phase"), fecha = campo(av, "Transition date");
      sel.value = destino.name; sel.dispatchEvent(new marco.contentWindow.Event("change", {bubbles: true}));
      fecha.value = "01/12"; fecha.dispatchEvent(new marco.contentWindow.Event("input", {bubbles: true}));
      const t = $("[data-transicion-explicacion]", av)?.textContent;
      assert(t?.includes(" h of light per day until 01/12 at " + destino.lights_on) && t.endsWith("The change is immediate, with no gradual adjustment."), "explicación inglesa: " + t);
      assert(!$("input[type=time]", av), "inglés todavía ofrece elegir hora");
    } finally { marco.remove(); await post("phases", {automatic: fases.automatic}); if (idioma === null) localStorage.removeItem("cp-web:idioma"); else localStorage.setItem("cp-web:idioma", idioma); }
  });

  // Ciclo de cultivo en Fases: el /state se simula (conEstado) y los POST de activar se capturan (conActivar); el master no cambia.
  const cicloDe = (entradas, extra = {}) => ({started_on: entradas[0].started_on, day: 18, week: 3, entries: entradas, ...extra});

  const tarjetaFase = (nombre) => $$("#app details.fase").find((d) => d.querySelector("h2")?.textContent === nombreFase(nombre));

  const botonEn = (raiz, texto) => $$("button", raiz).find((b) => b.textContent === texto);

  const confirmacionDe = (tarjeta) => tarjeta.querySelector("[data-ciclo-confirmar]");

  await test("ciclo: en Estado va lo que va de la fase, y debajo el ciclo sólo con dos fases o más", async () => {
    const dos = [{phase: "vege", started_on: "2026-09-01", days: 28}, {phase: "flora", started_on: "2026-09-29", days: 18}];
    for (const [ciclo, esperado] of [[cicloDe(dos), "Ciclo: día 18, semana 3"], [cicloDe(dos.slice(0, 1)), undefined], [cicloDe(dos, {day: null, week: null}), undefined]]) {
      await conEstado((s) => { s.cycle = ciclo; s.phase_progress = {started_on: "2026-10-12", day: 5, week: 1}; }, async () => {
        const linea = $(".phase-card .phase-ciclo")?.textContent, avance = $(".phase-card [data-fase-avance]")?.textContent;
        assert(linea === esperado, "línea del ciclo (se esperaba «" + esperado + "»): " + linea);
        assert(avance === "día 5, semana 1", "lo que va de la fase, junto al nombre: " + avance);
      });
    }
  });

  await test("ciclo: Fases dice la fase activa arriba y, en el historial, el total y una línea por entrada", async () => {
    await conEstado((s) => { s.cycle = cicloDe([{phase: "vege", started_on: "2026-09-01", days: 28}, {phase: "flora", started_on: "2026-09-29", days: 18}]); }, async () => {
      const historial = $("#app [data-ciclo-historial]");
      assert($("#app [data-ciclo] .ciclo-activo b")?.textContent === nombreFase((await get("phases")).active), "falta la fase activa arriba");
      assert($("summary", historial).textContent === "Historial del ciclo", "cabecera: " + $("summary", historial).textContent);
      assert($("[data-ciclo-total]", historial).textContent === "Día 18 del ciclo (semana 3) · empezó el 01/09", "total del ciclo");
      const lineas = $$(".ciclo-historial-lista li", historial).map((p) => p.textContent);
      assert(!historial.open && JSON.stringify(lineas) === JSON.stringify(["Vegetativo · 01/09 a 28/09, 28 días", "Floración · día 18 · desde 29/09"]), "líneas: " + lineas.join(" | "));
    }, "fases");
    await conEstado((s) => { s.cycle = {started_on: null, day: null, week: null, entries: []}; }, async () => {
      assert($("#app [data-ciclo] .ciclo-activo") && $("#app [data-ciclo-historial]") && !$("#app [data-ciclo-total]"), "sin ciclo quedan la fase y el historial, sin total");
    }, "fases");
  });

  await test("ciclo: Fases lista los ciclos anteriores con Resumen (JSON) y dice cuando no hay ninguno", async () => {
    // fin es el día en que empezó el ciclo siguiente (excluido): la fila muestra hasta fin − 1 día.
    const archivo = {ciclos: [{n: 1, inicio: "2026-09-01", fin: "2026-09-29", dias: 28}, {n: 2, inicio: "2026-09-29", fin: "2026-10-10", dias: 11}]};
    await conEstado((s) => { s.cycle = cicloDe([{phase: "vege", started_on: "2026-10-10", days: 8}]); }, async () => {
      const filas = $$("#app [data-ciclo-anterior]");
      assert(filas.length === 2, "faltan filas de ciclos anteriores: " + filas.length);
      assert(filas[0].textContent.includes("Ciclo 1 · 01/09 – 28/09 · 28 días"), "fila 1: " + filas[0].textContent);
      assert(filas[1].textContent.includes("Ciclo 2 · 29/09 – 09/10 · 11 días"), "fila 2: " + filas[1].textContent);
      assert(botonEn(filas[0], "Resumen (JSON)") && botonEn(filas[1], "Resumen (JSON)"), "falta Resumen (JSON) en alguna fila");
    }, "fases", {archivo});
    await conEstado((s) => { s.cycle = cicloDe([{phase: "vege", started_on: "2026-10-10", days: 8}]); }, async () => {
      const seccion = $("#app [data-ciclos-anteriores]");
      assert(seccion && seccion.textContent.includes("Todavía no hay ciclos archivados") && !$("#app [data-ciclo-anterior]"), "sin ciclos, la sección no dice nada");
    }, "fases", {archivo: {ciclos: []}});
  });

  await test("ciclo: Datos (CSV) baja cada día del ciclo, une los archivos con un solo encabezado y lista los días sin datos", async () => {
    // Ciclo 1: 01/07 a 23/09 (fin 24/09 excluido) = 85 días. El 05/07 no tiene archivo (404) y se saltea.
    const archivo = {ciclos: [{n: 1, inicio: "2026-07-01", fin: "2026-09-24", dias: 85}]};
    const encabezado = "ts,room,kind,id,value,cause,min,max,n";
    const pedidos = [], progreso = {}, descarga = {blob: null, nombre: ""};
    const create0 = URL.createObjectURL, click0 = HTMLAnchorElement.prototype.click;
    await conEstado((s) => { s.cycle = cicloDe([{phase: "vege", started_on: "2026-10-10", days: 8}]); }, async () => {
      const fila = $("#app [data-ciclo-anterior]");
      const datos = fila && $$("button", fila).find((b) => b.textContent === "Datos (CSV)");
      assert(datos && botonEn(fila, "Resumen (JSON)"), "falta Datos (CSV) junto a Resumen (JSON)");
      const f1 = window.fetch;
      window.fetch = (u, o) => {
        const s = String(u);
        if (!s.includes("/cp/api/export")) return f1(u, o);
        const dia = new URL(s, location.href).searchParams.get("date");
        pedidos.push(dia);
        if (dia === "2026-07-12") progreso.dia12 = $("#app [data-ciclo-csv-estado]")?.textContent || "";
        if (dia === "2026-07-05") return Promise.resolve(new Response(JSON.stringify({ok: false, error: "no hay datos de ese día"}), {status: 404, headers: {"Content-Type": "application/json"}}));
        return Promise.resolve(new Response(encabezado + "\n" + dia + "T12:00:00,Sala,temp,1,20,,,,1\n", {status: 200}));
      };
      try {
        URL.createObjectURL = (b) => { descarga.blob = b; return "blob:ciclo-csv"; };
        HTMLAnchorElement.prototype.click = function() { descarga.nombre = this.download; };
        await clic(datos);
        await until(() => descarga.blob, "la descarga del CSV del ciclo", 20000);
        const texto = await descarga.blob.text(), lineas = texto.split("\n").filter(Boolean);
        assert(pedidos.length === 85 && pedidos[0] === "2026-07-01" && pedidos.at(-1) === "2026-09-23", "días pedidos: " + pedidos.length);
        assert(progreso.dia12 === "día 12 de 85", "avance al pedir el 12/07: " + progreso.dia12);
        assert(descarga.nombre === "ciclo-1-2026-07-01.csv", "nombre: " + descarga.nombre);
        assert(lineas[0] === encabezado && lineas.filter((l) => l === encabezado).length === 1, "encabezado repetido o ausente");
        assert(lineas.length === 85 && !texto.includes("2026-07-05"), "filas: " + lineas.length + " (esperaba 85 con el 05/07 salteado)");
        const estado = $("#app [data-ciclo-csv-estado]")?.textContent || "";
        assert(estado.includes("05/07"), "no lista el día sin datos al final: " + estado);
        assert(!datos.disabled, "el botón quedó deshabilitado al terminar");
      } finally { window.fetch = f1; URL.createObjectURL = create0; HTMLAnchorElement.prototype.click = click0; }
    }, "fases", {archivo});
  });

  await test("ciclo: Activar una fase que ya estuvo en el ciclo pide confirmación y Cancelar no manda nada", async () => {
    const antes = await get("phases"), otra = antes.phases.find((p) => p.name !== antes.active).name;
    await conActivar(async (enviados) => {
      await conEstado((s) => { s.cycle = cicloDe([{phase: otra, started_on: "2026-09-01", days: 18}]); }, async () => {
        const tarjeta = tarjetaFase(otra);
        assert(!visible(confirmacionDe(tarjeta)), "la confirmación tiene que arrancar oculta");
        await clic($(":scope > summary", tarjeta));
        await clic(botonEn(tarjeta, "Activar"));
        const conf = confirmacionDe(tarjeta);
        assert(visible($("[data-activar-resumen]", tarjeta)) && conf.hidden, "Activar no mostró el resumen antes de preguntar");
        await clic($("[data-activar-confirmar]", tarjeta));
        assert(tarjeta.open && visible(conf), "Activar ahora no abrió la confirmación");
        await clic(botonEn(conf, "Cancelar"));
        assert(conf.hidden && enviados.length === 0, "Cancelar mandó " + JSON.stringify(enviados));
      }, "fases");
    });
  });

  await test("ciclo: Ciclo nuevo y Mismo ciclo mandan la activación con o sin new_cycle", async () => {
    const antes = await get("phases"), otra = antes.phases.find((p) => p.name !== antes.active).name;
    await conActivar(async (enviados) => {
      await conEstado((s) => { s.cycle = cicloDe([{phase: otra, started_on: "2026-09-01", days: 18}]); }, async () => {
        await clic($(":scope > summary", tarjetaFase(otra)));
        await clic(botonEn(tarjetaFase(otra), "Activar"));
        await clic($("[data-activar-confirmar]", tarjetaFase(otra)));
        await clic(botonEn(confirmacionDe(tarjetaFase(otra)), "Ciclo nuevo"));
        await clic($("button.ghost", await until(() => $("[data-confirmar] textarea")?.closest("[data-confirmar]"), "las notas finales")));
        await until(() => enviados.length === 1, "el POST de Ciclo nuevo");
        assert(JSON.stringify(enviados[0]) === JSON.stringify({name: otra, new_cycle: true}), "Ciclo nuevo mandó " + JSON.stringify(enviados[0]));
        await sleep(150); // save redibuja Fases: se busca la tarjeta de nuevo.
        await clic($(":scope > summary", tarjetaFase(otra)));
        await clic(botonEn(tarjetaFase(otra), "Activar"));
        await clic($("[data-activar-confirmar]", tarjetaFase(otra)));
        await clic(botonEn(confirmacionDe(tarjetaFase(otra)), "Mismo ciclo"));
        await until(() => enviados.length === 2, "el POST de Mismo ciclo");
        assert(enviados[1].name === otra && !("new_cycle" in enviados[1]), "Mismo ciclo mandó " + JSON.stringify(enviados[1]));
      }, "fases");
    });
  });

  await test("ciclo: Activar una fase fuera del ciclo la activa sin preguntar", async () => {
    const antes = await get("phases"), otra = antes.phases.find((p) => p.name !== antes.active).name;
    await conActivar(async (enviados) => {
      await conEstado((s) => { s.cycle = cicloDe([{phase: antes.active, started_on: "2026-09-01", days: 18}]); }, async () => {
        const tarjeta = tarjetaFase(otra);
        await clic($(":scope > summary", tarjeta));
        await clic(botonEn(tarjeta, "Activar"));
        assert(visible($("[data-activar-resumen]", tarjeta)) && enviados.length === 0, "Activar no mostró el resumen antes de mandar");
        await clic($("[data-activar-confirmar]", tarjeta));
        await until(() => enviados.length === 1, "el POST de activar");
        assert(JSON.stringify(enviados[0]) === JSON.stringify({name: otra}), "activó con " + JSON.stringify(enviados[0]));
        assert(confirmacionDe(tarjeta).hidden, "mostró la pregunta de ciclo para una fase fuera del ciclo");
      }, "fases");
    });
  });

  await test("ciclo: un cambio sin guardar oculta la confirmación de Activar", async () => {
    const antes = await get("phases"), otra = antes.phases.find((p) => p.name !== antes.active).name;
    await conActivar(async (enviados) => {
      await conEstado((s) => { s.cycle = cicloDe([{phase: otra, started_on: "2026-09-01", days: 18}]); }, async () => {
        const tarjeta = tarjetaFase(otra), horas = campo(tarjeta, "Horas de luz");
        await clic($(":scope > summary", tarjeta));
        await clic(botonEn(tarjeta, "Activar"));
        await clic($("[data-activar-confirmar]", tarjeta));
        const conf = confirmacionDe(tarjeta);
        assert(visible(conf), "no apareció la confirmación");
        const original = horas.value;
        await escribir(horas, Number(original) === 16 ? 17 : 16);
        assert(conf.hidden, "la confirmación sigue visible con un cambio sin guardar");
        await escribir(horas, original);
        assert(enviados.length === 0, "se mandó un POST sin confirmar");
      }, "fases");
    });
  });

  // Los POST de cycle se capturan y se responden con {status, body} (400 para probar el motivo): el master no cambia.
  const conCiclo = async (fn, respuesta = {status: 200, body: {}}) => {
    const enviados = [], f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/cycle") && o?.method === "POST"
      ? (enviados.push(JSON.parse(o.body)), Promise.resolve(new Response(JSON.stringify(respuesta.body), {status: respuesta.status, headers: {"Content-Type": "application/json"}})))
      : f0(u, o);
    try { await fn(enviados); } finally { window.fetch = f0; }
  };

  const abrirHistorial = async () => {
    await clic($("[data-ciclo-historial] summary"));
    await clic($("[data-ciclo-editar]"));
  };

  // Dos entradas; la última es la activa, como manda el master.
  const fasesCiclo = async () => {
    const antes = await get("phases"), activa = antes.active, otra = antes.phases.find((p) => p.name !== activa).name;
    return {activa, otra, estado: (s) => { s.cycle = cicloDe([{phase: otra, started_on: "2026-09-01", days: 18}, {phase: activa, started_on: "2026-09-19", days: 3}]); }};
  };

  await test("ciclo: Ciclo nuevo pregunta con la activa; Cancelar no manda y Aceptar manda {new: true}", async () => {
    const {activa, estado} = await fasesCiclo();
    await conCiclo(async (enviados) => {
      await conEstado(estado, async () => {
        await clic($("#app [data-ciclo-cierre] > summary"));
        await clic($("#app [data-ciclo-nuevo]"));
        const panel = await until(() => $("[data-confirmar]"), "el panel de Ciclo nuevo");
        assert($$("[data-confirmar]").length === 1 && panel.textContent.includes(nombreFase(activa)), "el panel no nombra la activa: " + panel.textContent);
        await clic($("button.ghost", panel));
        assert(enviados.length === 0, "Cancelar mandó " + JSON.stringify(enviados));
        await clic($("#app [data-ciclo-nuevo]"));
        const panelSi = await until(() => $("[data-confirmar]"), "el panel de Ciclo nuevo");
        await clic($("button.danger", panelSi));
        await clic($("button.ghost", await until(() => $("[data-confirmar] textarea")?.closest("[data-confirmar]"), "las notas finales")));
        await until(() => enviados.length === 1, "el POST de Ciclo nuevo");
        assert(JSON.stringify(enviados[0]) === JSON.stringify({new: true}), "Ciclo nuevo mandó " + JSON.stringify(enviados[0]));
      }, "fases");
    });
  });

  await test("ciclo: Editar fechas arranca cerrado y muestra una fila por entrada, la última fija en la activa sin Quitar", async () => {
    const {activa, otra, estado} = await fasesCiclo();
    await conEstado(estado, async () => {
      assert($("#app [data-ciclo-editor]").hidden, "el editor tiene que arrancar cerrado");
      await abrirHistorial();
      const filas = $$("#app .ciclo-filas > .ciclo-fila");
      assert(filas.length === 2, "filas: " + filas.length);
      assert($("select", filas[0]).value === otra && $("input[type=date]", filas[0]).value === "2026-09-01", "la primera fila no refleja el estado");
      assert(botonEn(filas[0], "Quitar") && !botonEn(filas[1], "Quitar"), "Quitar tiene que estar en las no fijas, no en la activa");
      assert($("select", filas[1]).disabled && $("select", filas[1]).value === activa, "la última no quedó fija en la activa");
    }, "fases");
  });

  await test("ciclo: Agregar fase anterior inserta una fila vacía antes de la activa y Quitar la saca", async () => {
    const {activa, estado} = await fasesCiclo();
    await conEstado(estado, async () => {
      await abrirHistorial();
      await clic(botonEn($("#app [data-ciclo-editor]"), "Agregar fase anterior"));
      const filas = () => $$("#app .ciclo-filas > .ciclo-fila");
      assert(filas().length === 3, "Agregar no sumó una fila: " + filas().length);
      const nueva = filas()[1];
      assert($("select", nueva).value === "" && !$("select", nueva).disabled, "la fila nueva eligió una fase");
      assert($("input[type=date]", nueva).value === "", "la fila nueva eligió una fecha");
      assert($("select", filas()[2]).disabled && $("select", filas()[2]).value === activa, "la activa dejó de quedar última");
      const quitar = botonEn(nueva, "Quitar");
      await clic(quitar); await clic(quitar);
      assert(filas().length === 2, "Quitar no sacó la fila");
    }, "fases");
  });

  await test("ciclo: Guardar manda las entradas con la activa al final; un 400 muestra su motivo y el editor queda abierto", async () => {
    const {activa, otra, estado} = await fasesCiclo();
    await conCiclo(async (enviados) => {
      await conEstado(estado, async () => {
        await abrirHistorial();
        await escribir($("input[type=date]", $$("#app .ciclo-filas > .ciclo-fila")[0]), "2026-09-05");
        await clic($("#app [data-ciclo-guardar]"));
        await until(() => enviados.length === 1, "el POST de cycle");
        const esperado = {entries: [{phase: otra, started_on: "2026-09-05"}, {phase: activa, started_on: "2026-09-19"}]};
        assert(JSON.stringify(enviados[0]) === JSON.stringify(esperado), "cuerpo: " + JSON.stringify(enviados[0]));
      }, "fases");
    });
    await conCiclo(async (enviados) => {
      await conEstado(estado, async () => {
        await abrirHistorial();
        await clic($("#app [data-ciclo-guardar]"));
        await until(() => enviados.length === 1, "el POST rechazado");
        await until(() => $$(".toast").some((t) => t.textContent.includes("las fechas del ciclo no pueden decrecer")), "el motivo del 400");
        assert(!$("#app [data-ciclo-editor]").hidden, "el 400 cerró el editor");
      }, "fases");
    }, {status: 400, body: {error: "las fechas del ciclo no pueden decrecer"}});
  });

  await test("ciclo: Guardar con una fecha vacía avisa y no manda nada", async () => {
    const {estado} = await fasesCiclo();
    await conCiclo(async (enviados) => {
      await conEstado(estado, async () => {
        await abrirHistorial();
        await escribir($("input[type=date]", $$("#app .ciclo-filas > .ciclo-fila")[0]), "");
        await clic($("#app [data-ciclo-guardar]"));
        assert(enviados.length === 0, "mandó con la fecha vacía: " + JSON.stringify(enviados));
        assert($$(".toast").some((t) => t.textContent.includes("Falta una fecha")), "no avisó la fecha vacía");
      }, "fases");
    });
  });

  await test("ciclo: con cambios sin guardar en las fases, Ciclo nuevo y Guardar del ciclo quedan deshabilitados", async () => {
    const {activa, estado} = await fasesCiclo();
    await conCiclo(async (enviados) => {
      await conEstado(estado, async () => {
        const horas = campo(tarjetaFase(activa), "Horas de luz"), original = horas.value;
        await abrirHistorial();
        await escribir(horas, Number(original) === 16 ? 17 : 16);
        assert($("#app [data-ciclo-nuevo]").disabled && $("#app [data-ciclo-guardar]").disabled, "con cambios sin guardar el ciclo se podía mandar");
        assert(!$("#app [data-ciclo-cierre] > .nota").hidden, "falta el aviso de cambios sin guardar");
        await escribir(horas, original);
        assert(!$("#app [data-ciclo-nuevo]").disabled && !$("#app [data-ciclo-guardar]").disabled, "sin cambios el ciclo tendría que volver a estar habilitado");
        assert(enviados.length === 0, "se mandó un POST: " + JSON.stringify(enviados));
      }, "fases");
    });
  });

  await test("fases: la fecha de transición acepta día y mes con teclado numérico", () => conDiseno(async ({data}) => {
    data.phases.automatic = true;
    await abrir("fases");
    const puntual = $("[data-cambio-puntual]"); puntual.open = true;
    const on = campo(puntual, "Fecha de transición");
    assert(on.placeholder === "DD/MM" && on.inputMode === "numeric", "falta entrada de día y mes");
    await escribir(on, "1503");
    assert(on.value === "15/03", "no agregó la barra al escribir desde el teclado numérico");
  }));

  await test("fases: próxima fase sólo ofrece posteriores, incluido Secado desde Flora tardía", () => conDiseno(async ({data, llamadas}) => {
    data.phases.automatic = true;
    const base = data.phases.phases[0];
    data.state.time.local = "2026-11-02T12:00:00";
    const nombres = ["vege", "flora", "Flora tardía", "secado", "mi fase"];
    data.phases.phases = nombres.map((name) => ({...structuredClone(base), name}));
    for (const [i, active] of nombres.entries()) {
      data.phases.active = data.state.phase = active;
      await abrir("fases");
      const av = $("[data-cambio-puntual]"); av.open = true;
      const sel = campo(av, "Próxima fase");
      const ofrecidas = [...sel.options].map((o) => o.value);
      assert(JSON.stringify(ofrecidas) === JSON.stringify(["", ...nombres.slice(i + 1)]), active + " ofrece: " + ofrecidas.join(","));
      const programar = $$("button", av).find((b) => b.textContent === "Programar transición");
      await escribir(campo(av, "Fecha de transición"), "31/12");
      assert(programar.disabled, "sin destino no debe habilitar Programar");
      if (i < nombres.length - 1) {
        await elegir(sel, nombres[i + 1]);
        assert(!programar.disabled, "el destino posterior no permite programar desde " + active);
        if (active === "Flora tardía") {
          await clic(programar);
          assert(llamadas.some((p) => p.path === "phases/schedule" && p.body.name === "secado" && p.body.on === "2026-12-31"), "no envió Flora tardía → Secado");
        }
      }
    }
    data.phases.phases.pop();
    data.phases.active = data.state.phase = "secado";
    data.phases.scheduled = {name: "vege", on: "2099-12-31"};
    await abrir("fases");
    const av = $("[data-cambio-puntual]"); av.open = true;
    assert(campo(av, "Próxima fase").options.length === 1, "Secado sin fases posteriores debe quedar sin destinos");
    await escribir(campo(av, "Fecha de transición"), "31/12");
    assert($$("button", av).find((b) => b.textContent === "Programar transición").disabled, "Secado habilitó una transición sin destino");
    const cancelar = $$("button", av).find((b) => b.textContent === "Cancelar transición");
    assert(cancelar && !cancelar.disabled && av.textContent.includes("Programada: Vegetativo"), "una programación anterior debe seguir visible y cancelable");
  }));

  await test("fases: Día y Noche quedan parejos en escritorio y visibles al cambiar de ancho", async () => {
    await conFases(async () => {
      const marco = document.createElement("iframe");
      marco.style.cssText = "position:fixed;left:0;top:0;width:1400px;height:1000px;border:0;z-index:99;background:#fff";
      marco.src = location.pathname + "#fases";
      document.body.append(marco);
      try {
        const doc = await until(() => marco.contentDocument?.querySelector("details.fase") && marco.contentDocument, "Fases en escritorio");
        const fase = $("details.fase", doc); fase.open = true;
        const [dia, noche] = $$(".fase-dianoche .franja", fase);
        for (const ancho of [1400, 390, 1400]) {
          marco.style.width = ancho + "px";
          await until(() => marco.contentWindow.innerWidth === ancho, "ancho " + ancho);
          await sleep(80);
          const a = dia.getBoundingClientRect(), b = noche.getBoundingClientRect();
          assert(a.height > 100 && b.height > 100, "una franja quedó oculta a " + ancho);
          if (ancho >= 900) {
            assert(Math.abs(a.top - b.top) < 1 && Math.abs(a.bottom - b.bottom) < 1 && Math.abs(a.width - b.width) < 1,
              "tarjetas desparejas: Día " + JSON.stringify(a) + "; Noche " + JSON.stringify(b));
            const inputs = (el) => $$("input, select", el).filter((x) => x.getBoundingClientRect().height > 0).map((x) => x.getBoundingClientRect().top);
            const ai = inputs(dia), bi = inputs(noche);
            assert(ai.length === bi.length && ai.every((top, i) => Math.abs(top - bi[i]) < 1), "campos desalineados");
          } else assert(b.top >= a.bottom, "en celular las franjas deben apilarse");
        }
      } finally { marco.remove(); }
    });
  });

  await test("diseño C: Fases entra resumida con Sin luz o Luz continua y Agregar fase abre su formulario", () => conDiseno(async ({data}) => {
    data.phases.advanced = true;
    await abrir("fases", true);
    const fases = $$("#app details.fase");
    assert(fases.every((f) => !f.open), "alguna fase entra abierta");
    const res = fases.map((f) => $$(".resumen .fase-cols > span", f)[2].lastChild.textContent);
    assert(res[1] === "sin luz" && res[2] === "continua", "resúmenes especiales con horario o 0\u00a0h: " + res);
    assert(!/12:00|0\u00a0h/.test(res[1]) && !/07:00|24\u00a0h/.test(res[2]), "los resúmenes inventan un encendido");
    const nueva = $("#app [data-nueva-fase]");
    const botonAlta = $("[data-abrir-alta-fase]");
    assert(nueva.hidden && botonAlta.textContent === "+" && botonAlta.getAttribute("aria-label") === "Agregar fase", "falta el botón + accesible");
    await clic(botonAlta);
    assert(visible($("input", nueva)) && document.activeElement === $("input", nueva), "el + no abre ni enfoca el formulario");
  }));

  await test("pulido: la tarjeta de la fase dice cuánto falta de la transición programada, o que es hoy", async () => {
    for (const [dias, esperado] of [[null, null], [0, " · hoy"], [1, " · faltan 1 día"], [3, " · faltan 3 días"]]) {
      await conDiseno(async (fx) => {
        fx.data.phases.automatic = true;  // el master sólo hace la transición programada con el automático prendido
        if (dias !== null) {
          const d = new Date(fx.data.state.time.local.slice(0, 10) + "T12:00:00Z"); d.setUTCDate(d.getUTCDate() + dias);
          fx.data.phases.scheduled = {name: "continua", on: d.toISOString().slice(0, 10), at: null};
        }
        await abrir("fases", true);
        const linea = $("#app [data-ciclo] [data-transicion]").textContent;
        if (esperado === null) assert(!/pasa a/i.test(linea), "sin transición no debe prometer un cambio: " + linea);
        else assert(/^Pasa a /.test(linea) && linea.endsWith(esperado + "."), "dias " + dias + ": " + linea);
      });
    }
  });

  await test("diseño: el automático acompaña al plan y los botones del ciclo quedan accesibles", () => conDiseno(async ({data, llamadas}) => {
    data.phases.advanced = true;
    data.phases.automatic = true;
    data.phases.phases[0].duration_days = 30;  // con una duración ya hay plan que dibujar
    data.state.cycle = {started_on: "2026-11-01", entries: [{phase: "vege", started_on: "2026-11-01"}]};
    await abrir("fases", true);
    const fases = $$("#app details.fase"), lista = $$("#app .lista").find((l) => l.querySelector("details.fase"));
    assert(lista && fases.length >= 3 && fases.every((f) => lista.contains(f)), "las fases no están todas en un div.lista");
    const plan = $("[data-plan-barra]"), automatico = $("[data-fases-automatic]");
    const ciclo = $("[data-ciclo]");
    assert(!!plan, "falta la barra del plan");
    assert(!ciclo.contains(lista) && lista.contains($("[data-abrir-alta-fase]")), "el plan quedó anidado en Ciclo o perdió el botón +");
    assert(ciclo.nextElementSibling.contains(automatico) && ciclo.contains($("[data-cambio-puntual]")),
      "el control automático quedó lejos de su plan");
    await clic($("[data-ciclo-cierre] > summary"));
    for (const boton of [$("[data-ciclo-nuevo]"), $("[data-ciclo-terminar]")]) {
      boton.scrollIntoView({block: "center", behavior: "instant"});
      const r = boton.getBoundingClientRect();
      assert(visible(boton) && document.elementFromPoint(r.x + r.width / 2, r.y + r.height / 2)?.closest("button") === boton,
        "el botón quedó cubierto: " + boton.textContent);
    }
    assert(!$("[data-mode-fases]") && llamadas.length === 0, "la vista cambió el modo anterior o hizo un POST");
  }));

  await test("diseño: en 390 px el resumen de la fase tiene tres columnas y Activar va adentro", () => conDiseno(async () => {
    await abrir("fases", true);
    const plegada = $$("#app details.fase").find((d) => $$("button", d).some((b) => b.textContent === "Activar"));
    const boton = $$("button", plegada).find((b) => b.textContent === "Activar");
    const columnas = $$(".fase-cols > span", plegada).map((e) => e.getBoundingClientRect());
    assert(!visible(boton) && columnas.length === 3 && columnas.every((r, i) => i === 0 || r.left >= columnas[i - 1].right), "el resumen no tiene tres columnas o muestra Activar");
    await clic($(":scope > summary", plegada));
    assert(visible(boton), "queda inaccesible Activar");
    const activa = $$("#app details.fase").find((d) => $$(".pill", d).some((p) => p.textContent === "Activa"));
    const ph = $("h2", activa).getBoundingClientRect(), pill = $$(".pill", activa).find((p) => p.textContent === "Activa").getBoundingClientRect();
    assert(Math.abs((ph.top + ph.bottom) / 2 - (pill.top + pill.bottom) / 2) < 4 && pill.left >= ph.right, "el pill Activa no va al lado del título");
  }));

  await test("fases: no queda el aviso permanente de valores de fábrica", async () => {
    await abrir("fases", true);
    assert(!/valores de fábrica/.test($("#app").innerText), "sigue el aviso de fábrica: " + $("#app").innerText.slice(0, 240));
  });

  await test("fases: los campos de clima prescinden de texto redundante sobre el origen", async () => {
    await abrir("fases");
    assert($(".franja") && !$("[data-origen-objetivos]"), "la pantalla repite el origen de los objetivos");
  });

  await test("fases: «desde» sale en la activa y una inactiva no muestra su inicio viejo", async () => {
    const phases = JSON.parse(JSON.stringify(await get("phases")));
    const state = JSON.parse(JSON.stringify(await get("state")));
    const inactiva = phases.phases.find((p) => p.name !== phases.active);
    assert(inactiva, "no hay una fase inactiva");
    inactiva.started_on = "2020-01-02";
    // El master arma phase_progress con el started_on de la fase activa (master_estado.cpp): las dos fechas son la misma.
    phases.phases.find((p) => p.name === phases.active).started_on = "2026-03-01";
    state.phase = phases.active;
    state.phase_progress = {...(state.phase_progress || {}), started_on: "2026-03-01", day: 4, week: 1};
    await conGets({phases, state}, async () => {
      await abrir("fases");
      const activa = $$("#app details.fase").find((d) => $(".cab .pill", d)?.textContent === "Activa");
      const otra = $$("#app details.fase").find((d) => d !== activa);
      otra.open = true;
      assert(activa && /desde 01\/03/.test($("summary", activa).textContent), "la activa no muestra su inicio: " + (activa && activa.textContent));
      assert(otra && !/02\/01|2020/.test(otra.textContent), "la inactiva muestra su inicio viejo: " + (otra && otra.textContent));
    });
  });

  await test("fases: con dos ambientes de CO₂ se ve el propio y, al cambiar, el que no tiene objetivo", async () => {
    const nombre = (await get("phases")).active;
    await conGets({controllers: {controllers: [
      {id: "co2a", name: "Inyección", variable: "co2", enabled: true, source: {op: "single", points: []}, targets: [{phase: nombre, day: 800}], band: 50, outputs: [], pulse_s: 5, wait_s: 120},
      {id: "co2b", name: "Respaldo", variable: "co2", enabled: true, source: {op: "single", points: []}, targets: [], band: 50, outputs: [], pulse_s: 5, wait_s: 120},
    ]}}, async () => {
      await abrir("fases");
      const sel = $("[data-ambiente-co2]");
      const activa = $$("#app details.fase").find((d) => $(".cab .pill", d)?.textContent === "Activa");
      const co2 = () => $$(".resumen .fase-cols > span", activa).map((s) => s.textContent).find((x) => x.startsWith("CO₂"));
      assert(sel && sel.value === "co2a" && co2() === "CO₂800\u00a0ppm", "no muestra el CO₂ propio: " + (activa && activa.textContent));
      await elegir(sel, "co2b");
      assert(co2() === undefined && campo(activa, "CO₂ ppm").value === "", "al cambiar sigue el objetivo del otro ambiente: " + co2());
    });
  });

  await test("fases: Guardar fases no manda activa, programada ni light_pct, y no cambia la activa", async () => {
    const antes = await get("phases");
    await abrir("fases");
    const horas = campo($("#app details.fase[open]"), "Horas de luz");
    await escribir(horas, horas.value === "18" ? "17" : "18");
    const posts = [];
    const f0 = window.fetch;
    window.fetch = (u, o) => {
      if (String(u).endsWith("/cp/api/phases") && o?.method === "POST") {
        posts.push(JSON.parse(o.body));
        return Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      return f0(u, o);
    };
    try {
      await clic(guardarPantalla());
      await until(() => posts.length, "el POST de fases");
      const body = posts[0];
      assert(!("active" in body) && !("scheduled" in body), "el POST trae activa o programada: " + JSON.stringify(body).slice(0, 200));
      assert(body.phases.every((p) => !("light_pct" in p) && !("started_on" in p) && !("active" in p) && !("scheduled" in p)), "una fase manda de más: " + JSON.stringify(body.phases[0]));
      assert((await get("phases")).active === antes.active, "Guardar cambió la fase activa");
    } finally { window.fetch = f0; }
  });

  await test("fases: la transición programada dice «pasa a»", async () => {
    const phases = JSON.parse(JSON.stringify(await get("phases")));
    const otra = phases.phases.find((p) => p.name !== phases.active);
    phases.scheduled = {name: otra.name, on: "2026-12-01", at: "06:00"};
    phases.automatic = false;
    await conGets({phases}, async () => {
      await abrir("fases", true);
      // Sin el automático el master no la ejecuta (master.cpp): no se promete.
      assert(!/pasa a/i.test($("#app [data-transicion]").textContent), "promete un cambio que el master no hace: " + $("#app [data-transicion]").textContent);
    });
    phases.automatic = true;
    await conGets({phases}, async () => {
      await abrir("fases", true);
      const linea = $("#app [data-transicion]");
      assert(linea && /^Pasa a .* el 01\/12 a las 06:00/.test(linea.textContent), "transición: " + (linea && linea.textContent));
    });
  });

  await test("A3 quitar: Quitar fase del ciclo es danger y el primer toque no saca la fila", async () => {
    const {estado} = await fasesCiclo();
    await conEstado(estado, async () => {
      await abrirHistorial();
      await clic(botonEn($("#app [data-ciclo-editor]"), "Agregar fase anterior"));
      const filas = () => $$("#app .ciclo-filas > .ciclo-fila");
      const nueva = filas()[1];
      const quitar = botonEn(nueva, "Quitar");
      assert(quitar && quitar.classList.contains("danger"), "Quitar del ciclo no es danger: " + (quitar && quitar.className));
      await clic(quitar);
      assert(filas().length === 3, "el primer toque ya sacó la fila");
      assert(/^Confirmar: quitar$/.test(quitar.textContent), "el primer toque no pide confirmación: " + quitar.textContent);
      await clic(quitar);
      assert(filas().length === 2, "la confirmación no sacó la fila");
    }, "fases");
  });
