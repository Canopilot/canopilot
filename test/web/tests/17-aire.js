  {
    const control = () => $("[data-aire-seccion=control]");
    const modo = () => $("[data-aire-modo]");
    const boton = (accion) => $("[data-aire-accion='" + accion + "']");
    const guardarControl = () => $(".barra-guardar button", control());
    const elegir = async (select, value) => {
      select.value = value;
      select.dispatchEvent(new Event("change", {bubbles: true}));
      await sleep(60);
    };

    await test("aire: página propia con consigna, canopy y los tres modos", async () => {
      const st = await get("state");
      await abrir("ajustes");
      assert(!$("#app [data-seccion-ajustes=aire]"), "Ajustes todavía duplica Aire");
      await abrir("ajustes/aire");
      assert(location.hash === "#aire/control", "el enlace viejo tiene que llevar a Aire");
      assert(modo().value === st.aire.mode, "el modo refleja /state");
      assert([...modo().options].map((o) => o.textContent).join("|") === "Dinámico|Fijo|Manual", "modos incorrectos");
      assert(campo(control(), "Modo") === modo(), "el selector se llama Modo");
      assert(!control().textContent.includes("Busca la consigna mirando el canopy"), "Aire repite la explicación genérica");
      assert($("[data-aire-consigna]") && $("[data-aire-canopy]"), "faltan las métricas de consigna y canopy");
    });

    await test("aire: Manual aplica sólo los ajustes elegidos y usa las velocidades en inglés", () => {
      const settings = [{entity:"number/Consigna",kind:"number",value:24,min:18,max:28,step:1},
        {entity:"select/Modo",kind:"select",value:"Frío",options:["Frío","Seco","Ventilar"]},
        {entity:"select/Ventilador",kind:"select",value:"Baja",options:["Auto","Baja","Media","Alta"]}];
      return conEstado((fx) => { Object.assign(fx.aire, {output:"aire/aire",device:"aire",mode:"phase",idle:"",equipment:{device:"aire",assistant:true,configured:true}}); }, async () => {
        const anterior = window.fetch, llamadas = [];
        window.fetch = (url, o) => {
          const ruta = String(url).split("/cp/api/")[1];
          if (o?.method !== "POST" || !["settings","devices/setting","manual","auto"].includes(ruta)) return anterior(url, o);
          const data = JSON.parse(o.body); llamadas.push({ruta, data});
          return Promise.resolve(new Response("{\"ok\":true}"));
        };
        try {
          await abrir("aire");
          const temp = $("[data-aire-manual*=Consigna]"), fan = $("[data-aire-manual*=Ventilador]"), equipo = $("[data-aire-manual$=Modo]");
          assert(!visible(temp), "los ajustes Manual están a la vista en Dinámico");
          await elegir(modo(), "manual");
          assert(visible(temp) && visible(fan) && visible(equipo), "faltan ajustes en Manual");
          assert([...fan.options].filter((o) => o.value).map((o) => o.textContent).join(",") === "HIGH,MID,LOW,AUTO", "opciones de ventilador");
          await escribir(temp, 29);
          assert(guardarControl().disabled, "se puede pedir una temperatura fuera de rango");
          await escribir(temp, 25);
          await elegir(fan, "Alta");
          assert(!llamadas.length, "elegir mandó una orden");
          await clic(guardarControl());
          await until(() => llamadas.length === 3, "guardar Manual, consigna y ventilador");
          assert(llamadas[0].ruta === "settings" && llamadas[0].data.aire.mode === "manual", "no cedió antes el control dinámico");
          assert(llamadas.slice(1).map((x) => [x.ruta,x.data.entity,x.data.value].join(":")).join(",") === "devices/setting:number/Consigna:25,devices/setting:select/Ventilador:Alta", "mandó otros cambios: " + JSON.stringify(llamadas));
        } finally { window.fetch = anterior; }
      }, "aire", {devices:{devices:[{id:"aire",links:[],settings}],dados_de_baja:[]}});
    });

    await test("aire: Modo ofrece Calor sólo a un equipo frío y calor", async () => {
      const settings = [{entity:"select/Modo",kind:"select",value:"Frío",options:["Frío","Seco","Ventilar","Calor"]}];
      for (const [tipo, conCalor] of [["Frío", false], ["Frío y calor", true]]) {
        await conEstado((fx) => { Object.assign(fx.aire, {output:"aire/aire",device:"aire",mode:"phase",idle:"",equipment:{device:"aire",assistant:true,configured:true,type:tipo}}); }, async () => {
          await abrir("aire");
          const equipo = $("[data-aire-manual$=Modo]");
          assert(equipo, "falta Modo del equipo");
          assert([...equipo.options].some((o) => o.value === "Calor") === conCalor, "Calor en Modo con tipo " + tipo);
        }, "aire", {devices:{devices:[{id:"aire",links:[],settings}],dados_de_baja:[]}});
      }
    });

    await test("aire: consigna mínima dinámica validada y guardada", async () => {
      const {aire: {equipment: _equipment, forced_off: _forcedOff, ...antes}} = await get("settings");
      try {
        await post("settings", {aire: {mode: "phase", min_c: 20, max_c: 24}});
        await abrir("aire");
        await clic($("[data-aire-desplegar]")); // El sim no tiene nodo IR, modo y consignas arrancan plegados
        const ajustes = $("details", control());
        ajustes.open = true;
        const minima = campo(ajustes, "Consigna mínima (°C)"), maxima = campo(ajustes, "Consigna máxima (°C)");
        assert(visible(minima) && minima.value === "20", "falta la mínima inicial de 20 °C");
        assert(!campo(ajustes, "Sin respuesta (min)") && !$('[data-campo=no_response_min]'), "no_response_min queda sólo en la API");
        await escribir(minima, "16");
        assert(guardarControl().disabled, "la mínima no puede bajar de 17 °C");
        await escribir(minima, "24");
        assert(guardarControl().disabled, "la mínima debe ser menor que la máxima");
        await escribir(minima, "23.5");
        assert(guardarControl().disabled, "la mínima queda al menos 1 °C por debajo de la máxima");
        await escribir(minima, "23");
        await escribir(maxima, "23");
        assert(guardarControl().disabled, "bajar la máxima también valida la mínima");
        await escribir(maxima, "24");
        await clic(guardarControl());
        await until(async () => (await get("settings")).aire.min_c === 23, "mínima guardada");
        await elegir(modo(), "fixed");
        assert(!visible(minima), "Fijo oculta la mínima dinámica");
        await elegir(modo(), "manual");
        assert(!visible(minima), "Manual oculta la mínima dinámica");
      } finally {
        await post("settings", {aire: {mode: antes.enabled ? "phase" : "manual", ...antes}});
      }
    });

    await test("aire: Cuidar el VPD viene apagado, muestra la banda sana al tildarlo y se guarda", async () => {
      const {aire: {equipment: _equipment, forced_off: _forcedOff, ...antes}} = await get("settings");
      try {
        assert(antes.vpd_care === false && antes.healthy_c === 1, "de fábrica no viene apagado: " + JSON.stringify(antes));
        await post("settings", {aire: {mode: "phase", band_c: 0.4}});
        await abrir("aire");
        await clic($("[data-aire-desplegar]")); // El sim no tiene nodo IR, modo y consignas arrancan plegados
        const ajustes = $("details", control());
        ajustes.open = true;
        const cuidar = $("[data-campo=vpd_care]", ajustes), sana = campo(ajustes, "Banda sana ± (°C)");
        assert(visible(cuidar) && !cuidar.checked && !visible(sana), "la opción no arranca apagada y sin su banda");
        await clic(cuidar);
        assert(visible(sana) && sana.value === "1", "al tildarla falta la banda sana de 1 °C");
        for (const mal of ["0.4", "3.5", ""]) {
          await escribir(sana, mal);
          assert(guardarControl().disabled, "deja guardar una banda sana de «" + mal + "»");
        }
        await escribir(campo(ajustes, "Margen ± (°C)"), "0.7");
        await escribir(sana, "0.7");
        assert(guardarControl().disabled && /más ancha que el margen/.test(ajustes.textContent), "la banda sana no puede ser igual al margen");
        await escribir(sana, "1.5");
        await clic(guardarControl());
        await until(async () => (await get("settings")).aire.vpd_care === true, "la opción guardada");
        assert((await get("settings")).aire.healthy_c === 1.5, "no guardó la banda sana");
        await clic(cuidar);
        assert(!visible(sana) && !guardarControl().disabled, "destildada, la banda sana sigue a la vista o no deja guardar");
        await clic(guardarControl());
        await until(async () => (await get("settings")).aire.vpd_care === false, "la opción apagada");
        assert((await get("settings")).aire.healthy_c === 1.5, "apagarla pisó la banda sana");
        await elegir(modo(), "fixed");
        assert(!visible(cuidar), "Fijo muestra Cuidar el VPD");
      } finally {
        await post("settings", {aire: {mode: antes.enabled ? "phase" : "manual", ...antes}});
      }
    });

    await test("aire: explica falta de respuesta, falta de canopy y salida opcional", async () => {
      const casos = [
        [undefined, "El aire no logra bajar la temperatura"],
        [18, "El aire está enfriando pero no le alcanza la potencia"],
        [20, "El aire está enfriando pero no le alcanza la potencia"],
        [25, "El aire no está enfriando"],
        [23, "El aire no logra bajar la temperatura"],
        [22, "El aire no logra bajar la temperatura"]
      ];
      // El aire del sim ahora es del módulo (el climate/ de la Potencia) y en Manual la página
      // pliega la consigna y la salida de la rejilla, como con un nodo Aire. El caso es el de un módulo que corrige: Dinámico.
      for (const [outlet, texto] of casos) await conEstado((fx) => {
        Object.assign(fx.aire, {enabled: true, mode: "phase", idle: "sin_respuesta", emergency: false, mean: 26, temp: 26});
        delete fx.aire.outlet_c;
        if (outlet !== undefined) fx.aire.outlet_c = outlet;
      }, async () => {
        assert($('[data-aire-motivo]').textContent.includes(texto), "motivo incorrecto con salida " + outlet);
        const salida = $('[data-aire-salida]');
        assert(outlet === undefined ? !visible(salida) : visible(salida) && salida.textContent.includes("Del aire sale a " + outlet), "salida opcional incorrecta: " + salida.textContent);
      }, "aire");
      const enMinima = "El aire está en su mínima, 20 °C, y el canopy sigue en 22,7 °C; objetivo 22 °C";
      await conEstado((fx) => {
        Object.assign(fx.aire, {enabled: true, mode: "phase", idle: "sin_respuesta", emergency: false, mean: 22.7, temp: 22.7, outlet_c: 21, text: enMinima});
      }, async () => {
        assert($('[data-aire-motivo]').textContent === enMinima, "en la mínima no da los datos: " + $('[data-aire-motivo]').textContent);
      }, "aire");
      await conEstado((fx) => {
        Object.assign(fx.aire, {idle: "sin_canopy", emergency: false, setpoint: 23});
        delete fx.aire.outlet_c;
      }, async () => {
        assert($('[data-aire-motivo]').textContent.includes("Sin dato de la canopia: el aire quedó en 23"), "falta explicar la consigna sin canopia");
      }, "aire");
    });

    if ((await get("state")).aire.equipment?.assistant) await test("aire: muestra la salida real del nodo por SSE", async () => {
      const a = (await get("state")).aire;
      assert(a.outlet_c === 18.5, "falta la salida del nodo simulado en /state");
      await abrir("aire");
      assert(visible($('[data-aire-salida]')) && $('[data-aire-salida]').textContent.includes("18,5 °C"), "falta la lectura de la rejilla en Aire");
    });

    await test("aire: valida y guarda los ajustes en su propia página", async () => {
      const {aire: {equipment: _equipment, forced_off: _forcedOff, ...antes}} = await get("settings");
      try {
        await post("settings", {aire: {mode: "phase", step_max_c: 3, franja_settle_min: 45}});
        await abrir("aire");
        await clic($("[data-aire-desplegar]")); // El sim no tiene nodo IR, modo y consignas arrancan plegados
        const ajustes = $("details", control());
        ajustes.open = true;
        assert($$("h3", ajustes).map((el) => el.textContent).join("|") === "Cómo corrige|Seguridad|Sensores de la canopia", "grupos de ajustes incorrectos");
        assert(!campo(ajustes, "Paso máximo (°C)"), "Paso máximo sigue en la web");
        const ventana = campo(ajustes, "Promedia los últimos (min)");
        assert(visible(ventana), "Sigue la fase muestra Cómo corrige");
        await escribir(ventana, "45");
        assert(guardarControl().disabled && /intervalo entre revisiones/.test(ajustes.textContent), "una ventana inválida bloquea Guardar");
        await elegir(modo(), "fixed");
        assert(!visible(ventana) && visible(campo(ajustes, "Mirando los últimos (min)")), "Fija oculta corrección y conserva Seguridad");
        const dia = campo(control(), "Luces prendidas (°C)"), noche = campo(control(), "Luces apagadas (°C)");
        await escribir(dia, "");
        assert(guardarControl().disabled, "Fija requiere los dos valores");
        // El aire del sim es el climate/ de la Potencia, que informa 16-30 °C de a 1 (antes, sin
        // equipo, valía el rango de fábrica 18-28). La validación contra los límites del equipo es la misma.
        await escribir(dia, "31");
        assert(guardarControl().disabled && /Este equipo admite de 16 a 30 °C/.test(control().textContent), "Fija valida los límites del equipo");
        await escribir(dia, "26.5");
        assert(guardarControl().disabled && /de a 1 °C/.test(control().textContent), "Fija valida el paso del nodo");
        await escribir(dia, "26");
        await escribir(noche, "23");
        await clic(guardarControl());
        await until(async () => (await get("state")).aire.mode === "fixed", "que el master guarde Fija");
        const s = (await get("settings")).aire;
        assert(s.fixed_day_c === 26 && s.fixed_night_c === 23, "valores fijos incorrectos");
        assert(s.window_min === antes.window_min && s.step_max_c === 3, "Guardar Fija pisó ajustes ocultos");
        assert(s.franja_settle_min === 45, "Guardar Fija pisó la espera de franja configurada por API");
        await abrir("estado");
        // Con el módulo prendido el aire tiene su fila en Estado: la temperatura fija de la franja y, si el equipo todavía
        // no la tiene, también la que tiene ahora. Sin canopy ni ON/AUTO/OFF.
        const card = await until(() => $("a.fila-salida[data-aire]"), "la fila Aire en Estado");
        const c = (await get("state")).aire, sub = $(".salida-sub", card).textContent;
        assert(c.fixed === null || c.fixed === 26 || c.fixed === 23, "el master no publica la fija guardada: " + c.fixed);
        const fija = Number.isFinite(c.fixed) ? "fijo, en " + c.fixed : "fijo, en " + c.setpoint;
        assert(sub.startsWith(fija + "\u00a0°C") && !/Canopy/.test(card.textContent), "la fila no dice la fija, o muestra canopy: " + sub + " con " + JSON.stringify([c.fixed, c.setpoint]));
        assert(card.getAttribute("href") === "#aire" && !$(".selector-salida", card), "la fila no lleva a Aire o trae ON/AUTO/OFF");
        assert(!/próxima revisión|La que tenía el aire/i.test(card.textContent), "la fila muestra texto de rutina: " + card.textContent);
        await abrir("aire");
        await clic($("[data-aire-desplegar]")); // Sin nodo IR arrancan plegados
        await elegir(modo(), "manual");
        $("details", control()).open = true;
        assert(!visible(campo(control(), "Luces prendidas (°C)")) && !visible(campo(control(), "Promedia los últimos (min)")) &&
          visible(campo(control(), "Mirando los últimos (min)")), "Manual conserva sólo Seguridad y sensores");
        await clic(guardarControl());
        await until(async () => (await get("state")).aire.mode === "manual", "que el master guarde Manual");
        await abrir("estado");
        // En Manual el módulo no maneja: no hay tarjeta (si hay salida de aire, vuelve a Salidas como cualquier otra).
        assert(!!$("[data-aire]") === aireDedicado((await get("state")).aire), "la tarjeta Manual no coincide con el tipo de salida");
      } finally {
        await post("settings", {aire: {mode: antes.enabled ? "phase" : "manual", ...antes}});
      }
    });

    // El fixture opcional de sim/cuarto.sh levanta un nodo Aire independiente (WEB_TEST_AIRE=1).
    if ((await get("state")).aire.equipment?.assistant) await test("aire: lista, barrido, prueba y guardado con el nodo simulado", async () => {
      await abrir("aire");
      const asistente = $("[data-aire-asistente]");
      assert(boton("cambiar").textContent === "Configurar equipo" && !boton("cambiar").classList.contains("ghost"), "la primera configuración tiene botón verde");
      await clic(boton("cambiar"));
      assert(visible(asistente), "Configurar equipo abre el asistente");
      await escribir($("input[type=search]", asistente), "midea");
      assert(boton("protocolo")?.textContent === "Midea IR", "el buscador no filtra Midea");
      await clic(boton("protocolo"));
      await until(() => visible($("[data-aire-protocolo]")) && $("[data-aire-protocolo]").textContent.includes("Midea IR"), "confirmación del protocolo del nodo");
      assert(!visible(boton("Calor")), "equipo frío no ofrece prueba de calor");
      await clic(boton("camino-buscar"));
      await clic(boton("buscar"));
      await until(() => !boton("cancelar").disabled, "que el nodo empiece el barrido");
      const forzar = $("[data-aire-forzar]");
      try {
        await clic(forzar);
        const panelForzar = await until(() => $("[data-confirmar]"), "la confirmación de forzar");
        await clic($("button.danger", panelForzar));
        await until(() => /cancelada/.test($("[data-aire-busqueda]").textContent) && forzar.textContent === "Retomar control", "forzado cancela la búsqueda");
        assert(boton("buscar").disabled && boton("camino-buscar").disabled, "no se puede buscar mientras está forzado");
        assert(asistente.textContent.includes("Quitar el apagado forzado para probar"), "falta explicar cómo habilitar las pruebas");
        await clic(boton("camino-lista"));
        assert(!boton("protocolo").disabled, "forzado permite elegir protocolo");
        await clic(boton("protocolo"));
        assert(["Prender", "Mínima", "Máxima", "Calor"].every((n) => boton(n).disabled) && !boton("Apagar").disabled, "forzado permite sólo Apagar");
      } finally {
        await post("auto", {output: (await get("state")).aire.output});
        await until(() => forzar.textContent === "Forzar apagado", "apagado forzado liberado");
      }
      await clic(boton("camino-buscar"));
      await clic(boton("buscar"));
      await until(() => !boton("ese").disabled, "botón Respondió durante el barrido");
      await clic(boton("ese"));
      const candidato = await until(() => !boton("candidato")?.disabled && boton("candidato"), "candidato del nodo");
      const protocolo = candidato.textContent;
      await clic(candidato);
      await until(() => visible(boton("Prender")) && !boton("Prender").disabled, "Prender habilitado");
      await elegir($("[data-aire-tipo]"), "Frío y calor");
      await until(() => visible(boton("Calor")) && !boton("Calor").disabled, "prueba Calor para frío y calor");
      await clic(boton("Prender"));
      const verificado = $("[data-aire-verificado]");
      await until(() => !verificado.disabled, "que se pueda confirmar la respuesta");
      assert(boton("guardar-equipo").disabled, "Guardar requiere confirmar respuesta");
      await clic(verificado);
      await clic(boton("guardar-equipo"));
      await until(() => asistente.hidden && visible(boton("cambiar")), "resumen de equipo guardado");
      const {equipment} = (await get("state")).aire;
      assert(equipment.configured && equipment.protocol === protocolo && equipment.type === "Frío y calor", "configuración distinta de la probada");
      assert(equipment.tested_at > 0, "falta fecha de prueba");
      await abrir("aire");
      assert(!visible($("[data-aire-asistente]")), "el equipo guardado abre compacto");
      await until(() => $("[data-aire-motivo]").hidden && !$("[data-aire-motivo]").textContent, "Aire sin motivo de rutina");
      assert(boton("cambiar").textContent === "Cambiar protocolo" && boton("cambiar").classList.contains("ghost"), "Cambiar protocolo es secundario");
      await clic(boton("cambiar"));
      assert(visible($("[data-aire-asistente]")), "Cambiar vuelve a abrir el asistente");
    });
  }
