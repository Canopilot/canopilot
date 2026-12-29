// Pantalla Estado: tarjetas, observaciones, historial corto y avisos del estado.

  await test("Estado: nombres por rol y duplicados conservan las claves de navegación", async () => {
    const links = [
      {entity: "switch/Salida 5", key: "ajeno/canal5", role: "deshumidificador"},
      {entity: "switch/Salida 8", key: "diseno/salida_8", role: "ventilador"},
      {entity: "switch/Salida 12", key: "diseno/salida_12", role: "ventilador"},
      {entity: "switch/Salida 6", key: "diseno/salida_6", role: "aire", label: "Aire del fondo 🌱"}];
    await conSalidasDiseno(links.map((l) => salidaDiseno(l.key)), links, async (fx, ordenes) => {
      for (const [i, esperado] of ["Deshumidificador", "Ventilador · Salida 8", "Ventilador · Salida 12", "Aire del fondo 🌱"].entries()) {
        const fila = salida(links[i].key);
        assert($("summary", fila).textContent.includes(esperado), "nombre visible incorrecto: " + fila.textContent);
        await clic($("summary", fila));
        assert($("a.salida-equipo", fila).getAttribute("href") === "#dispositivos?salida=" + encodeURIComponent(links[i].key), "el nombre cambió la clave de navegación");
      }
      assert(ordenes.length === 0 && fx.outputs.every((o, i) => o.key === links[i].key), "mostrar nombres modificó salidas o envió órdenes");
    });
  });

  const obsSalida = (fx, values = {}) => {
    fx.controllers = [];
    fx.outputs = [{key: "nodo/aire", climate: true, on: true, owner: "manual", cause: "manual", since_s: 1,
      manual: true, manual_remaining_s: null, manual_until_s: null, observed: true,
      manual_cmd: {on: true, mode: "heat", temp: 27.25},
      command: {on: true, mode: "heat", temp: 27.25, cause: "manual"},
      effective_command: {on: true, mode: "heat", temp: 27.5},
      reported: {on: true, on_age_s: 2, mode: "heat", mode_age_s: 2, temp: 27.5, temp_age_s: 120, level: null, level_age_s: null},
      ...values}];
  };

  // Estado abierta muestra el uso y los botones: lo reportado aparece sólo si no coincide con la orden.
  await test("observación ui: sin diferencias (el redondeo de la consigna no cuenta) Estado no repite pedido, orden ni lo reportado", async () => {
    await conEstado((fx) => obsSalida(fx), async () => {
      const row = salida("nodo/aire");
      assert(!$(".observacion-salida", row) && !$$(".detalle .pill", row).some((p) => !p.closest(".manual-confirmacion")), "repite lo reportado sin diferencias: " + row.innerText);
      assert($$(".selector-salida button", row).length === 3, "falta el selector");
      assert(document.documentElement.scrollWidth <= innerWidth, "detalle produce scroll horizontal");
    });
  });

  await test("observación ui: ON igual no confirma modo distinto ni fabrica objetivo ausente", async () => {
    await conEstado((fx) => obsSalida(fx, {reported: {on: true, on_age_s: 2, mode: "cool", mode_age_s: 2, temp: 24, temp_age_s: 2}}), async () => {
      const row = salida("nodo/aire");
      assert(/Sin confirmar/.test($$(".manual-confirmacion", row).pop().innerText), "ON confirma una configuración distinta");
      assert(/Frío/.test($('[data-reported-field="mode"]', row).innerText), "no muestra modo recibido");
    });
    await conEstado((fx) => obsSalida(fx, {reported: {on: true, on_age_s: 2, mode: "heat", mode_age_s: 2, temp: null, temp_age_s: null}}), async () => {
      const row = salida("nodo/aire"), target = $('[data-reported-field="temp"]', row);
      assert(/Sin confirmar/.test($$(".manual-confirmacion", row).pop().innerText), "inventa confirmación de consigna");
      assert(/sin dato/i.test(target.innerText) && !/27|°C/.test(target.innerText), "usa el pedido como lectura real");
    });
  });

  await test("observación ui: manual ON bloqueado conserva pedido y explica orden OFF sin mandar nada", async () => {
    let posts = 0; const f0 = window.fetch;
    window.fetch = (u, o) => { if (o && o.method === "POST") posts++; return f0(u, o); };
    try {
      await conEstado((fx) => obsSalida(fx, {key: "nodo/bomba", climate: false, on: false, observed: false,
        manual_cmd: {on: true}, command: {on: false, cause: "bomba sin válvula abierta (manual)"},
        effective_command: {on: false}, reported: {on: false, on_age_s: 2}}), async () => {
        const row = salida("nodo/bomba"), p = $(".observacion-salida", row);
        assert(p, "falta detalle de confirmación");
        assert(/Prendid/.test($(".pedido-salida", p).innerText), "perdió pedido aceptado");
        assert(/Apagad/.test($(".orden-salida", p).innerText), "confunde pedido con orden efectiva");
        assert(/bomba sin válvula abierta/.test($(".causa-salida", p).innerText), "falta motivo");
        assert(/Apagad/.test($('[data-reported-field="on"]', p).innerText), "no muestra OFF recibido");
      });
      assert(posts === 0, "abrir detalles envió una orden");
    } finally { window.fetch = f0; }
  });

  await test("observación ui: nivel recibido con edad y sin orden se muestra sin asumir consigna", async () => {
    await conEstado((fx) => obsSalida(fx, {key: "nodo/luz", climate: false, owner: "", manual: false, manual_cmd: null,
      command: null, effective_command: null, reported: {on: true, on_age_s: 2, level: 50.196078, level_age_s: 7}}), async () => {
      const row = salida("nodo/luz");
      assert(!$(".observacion-salida", row) && !$(".pedido-salida", row) && !$(".orden-salida", row), "fabrica orden o repite lo reportado: " + row.innerText);
    });
  });

  // Casos aislados, sin escribir en el master.
  await test("diseño Estado: bandas del control con límites inclusivos y objetivo sin banda en neutro", async () => {
    assert(MULTIPLICADOR_AVISO_ESTADO === 3, "X provisorio dejó de ser 3");
    for (const [v, objetivo, tol] of [["rh", 60, 5], ["vpd", 1.2, 0.15]]) {
      const control = {band: tol / 2, why: "demand", active: true}, banda = control.band / 2;
      // Se juzga el número que se ve: «pasos» son cifras de las que muestra la pantalla.
      const paso = 10 ** -VARS[v].dec;
      for (const signo of [-1, 1]) for (const [veces, pasos, esperado] of [[0, 0, "ok"], [1, 0, "ok"], [1, 1.5, "warn"], [2, 0, "warn"], [3, 0, "warn"], [3, 1.5, "bad"]]) {
        const valor = objetivo + signo * (veces * banda + pasos * paso), estado = colorLectura(v, valor, objetivo, control);
        assert(estado.clase === esperado, v + ": " + veces + " bandas y " + pasos + " pasos → " + estado.clase);
        assert(colorLectura(v, valor, objetivo, null).clase === "neutral", v + ": inventó un desvío sin banda");
        if (esperado === "bad") assert(estado.texto.includes(signo < 0 ? "bajo el objetivo" : "sobre el objetivo"), "falta dirección del desvío");
      }
      for (const sinObjetivo of [undefined, null]) {
        const neutro = colorLectura(v, objetivo, sinObjetivo, control);
        assert(neutro.clase === "neutral" && neutro.texto === null, v + ": inventó objetivo");
      }
      for (const why of ["demand", "in_band", "disabled", "co2_wait"]) {
        assert(colorLectura(v, objetivo + tol / 2, objetivo, {band: tol, why}).clase === "ok", v + ": el color sigue a " + why);
        assert(colorLectura(v, objetivo + 4 * tol, objetivo, {band: tol, why}).clase === "bad", v + ": " + why + " oculta un desvío grande");
      }
    }
    assert(colorLectura("temp", 22.8, 24, {band: 1, why: "in_band"}).texto === "1,2\u00a0°C bajo el objetivo", "el desvío no usa coma/unidad");
    assert(colorLectura("rh", 60, 60, {}).clase === "neutral", "sin banda del control inventa una tolerancia");
    assert(colorLectura("rh", null, 60, {band: 5}).texto === "Sin lectura", "sin lectura inventa un valor");
    // Temperatura (regla C): verde hasta ±1 °C inclusive, sea cual sea la banda del control.
    for (const band of [1, 4, 6]) {
      const control = {band, why: "demand", active: true}, objetivo = 24;
      for (const signo of [-1, 1]) for (const [grados, esperado] of [[0, "ok"], [1, "ok"], [1.04, "ok"], [1.1, "warn"]]) {
        const valor = objetivo + signo * grados, estado = colorLectura("temp", valor, objetivo, control);
        assert(estado.clase === esperado, "temp banda " + band + ": " + grados + " °C → " + estado.clase);
        assert(colorLectura("temp", valor, objetivo, null).clase === "neutral", "temp: inventó un desvío sin banda");
      }
      for (const why of ["demand", "in_band", "disabled", "co2_wait"]) {
        assert(colorLectura("temp", objetivo + 1, objetivo, {band, why}).clase === "ok", "temp: el color sigue a " + why);
        assert(colorLectura("temp", objetivo + 4 * band, objetivo, {band, why}).clase === "bad", "temp: " + why + " oculta un desvío grande");
      }
    }
    assert(colorLectura("temp", 25.5, 24, {band: 4}).clase === "warn", "temp: 1,5 °C con banda 4 tiene que ser amarillo");
  });

  await test("diseño Estado: desvío con banda por id, actuador prendido y objetivo vigente; sin control usa la fase", async () => {
    const phases = {phases: [{name: "prueba", lights_on: "06:00", light_minutes: 720, day: {temp: 24, rh: 40}, night: {temp: 18, rh: 30}}]};
    const controllers = {controllers: [{id: "otro", variable: "rh", enabled: true, band: 1, targets: [{phase: "prueba", day: 40, night: 30}]},
      {id: "hr-banda", variable: "rh", enabled: true, band: 5, targets: [{phase: "prueba", day: 60, night: 50}]}]};
    const comprobarColor = (m, esperado) => {
      const tema = document.documentElement.dataset.theme;
      try {
        for (const t of ["light", "dark"]) {
          document.documentElement.dataset.theme = t;
          const token = esperado === "bad" ? "--danger" : esperado === "neutral" ? "--ink" : "--" + esperado;
          const probe = h("span", {style: "color:var(" + token + ")"}); document.body.append(probe);
          try {
            const color = getComputedStyle(probe).color;
            if (!/Sin lectura/.test(m.innerText)) {
              const valor = $(".big .valor", m);
              assert(valor && getComputedStyle(valor).color === color, "la cifra no usa " + token + " en " + t);
            }
            if (esperado !== "neutral") {
              const chip = $(".estado-metrica", m);
              assert(chip && getComputedStyle(chip).color === color, "la píldora no usa " + token + " en " + t);
            }
          } finally { probe.remove(); }
        }
      } finally { if (tema === undefined) delete document.documentElement.dataset.theme; else document.documentElement.dataset.theme = tema; }
    };
    // Banda total 5: verde hasta ±2,5; aviso hasta tres semianchos (±7,5).
    for (const [value, why, esperado] of [[62, "demand", "ok"], [62.5, "demand", "ok"], [63, "in_band", "warn"], [67.5, "demand", "warn"], [67.6, "in_band", "bad"], [52.4, "demand", "bad"], [null, "no_data", "warn"]]) {
      await conEstado((fx) => {
        fx.phase = "prueba"; fx.light.state = "on";
        fx.sensors = [{key: "clima/rh", value, age_s: 2}];
        fx.controllers = [{id: "hr-banda", variable: "rh", value, target: 60, why, active: true, no_data: why === "no_data"}];
        fx.outputs = [{key: "prueba/deshumidificador", on: true, observed: true, manual: false, owner: "controlador"}];
      }, async () => {
        const m = $(".metric.rh");
        assert(m.dataset.estado === esperado, value + " con " + why + ": " + m.dataset.estado);
        assert(!!$(".estado-metrica", m) && !tarjeta("Control"), "falta estado integrado");
        assert($("summary [data-salida-estado]", salida("prueba/deshumidificador")).textContent === "Prendido", "el fixture no tiene el actuador prendido");
        comprobarColor(m, esperado);
      }, "estado", {phases, controllers});
    }
    await conEstado((fx) => {
      fx.phase = "prueba"; fx.light.state = "off"; fx.sensors = [{key: "clima/rh", value: 52, age_s: 2}];
      fx.controllers = [{id: "hr-banda", variable: "rh", value: 52, why: "demand", active: true}];
    }, async () => { assert($(".metric.rh").dataset.estado === "ok" && $(".metric.rh [data-objetivo]").textContent.includes("50\u00a0%"), "no usa el objetivo propio de noche"); }, "estado", {phases, controllers});
    // La temperatura compara con el objetivo de fase aunque falte un ambiente propio.
    for (const [light, value, esperado] of [["on", 25, "ok"], ["on", 27.1, "bad"], ["off", 18, "ok"]]) await conEstado((fx) => {
      fx.phase = "prueba"; fx.light.state = light; fx.aire = null; fx.controllers = []; fx.sensors = [{key: "clima/temp", value, age_s: 2}];
    }, async () => {
      const m = $(".metric.temp");
      assert(m.dataset.estado === esperado, "fase " + light + ": " + value + " → " + m.dataset.estado);
      assert((() => { const b = $(".sin-control", m); if (!b || b.tagName !== "BUTTON") return false; b.click(); const ok = /Armar ambiente/.test($(".motivo-alerta", m)?.textContent || ""); b.click(); return ok && !$(".motivo-alerta", m); })(), "falta el aviso sin control, o tocarlo no abre el motivo");
      comprobarColor(m, esperado);
    }, "estado", {phases, controllers: {controllers: []}});
    for (const conControl of [false, true]) await conEstado((fx) => {
      fx.phase = "sin-objetivo"; fx.controllers = conControl ? [{id: "hr", variable: "rh", value: 64, why: "demand", active: true}] : [];
      fx.sensors = [{key: "clima/rh", value: 64, age_s: 2}];
    }, async () => {
      const m = $(".metric.rh");
      assert(m.dataset.estado === "neutral" && !$(".estado-metrica:not([hidden])", m), "sin objetivo inventa un estado o una píldora");
      comprobarColor(m, "neutral");
    }, "estado", {phases: {phases: []}, controllers: {controllers: conControl ? [{id: "hr", variable: "rh", band: 5, enabled: true}] : []}});
  });

  await test("diseño Estado: número y píldora verdes aunque cambie el acento, en ambos temas", async () => {
    const acento = localStorage.getItem("cp-acento"), tema = document.documentElement.dataset.theme;
    try {
      localStorage.setItem("cp-acento", "rojo"); aplicarAcento();
      await conEstado((fx) => { fx.controllers = [{id: "t", variable: "temp", value: 24, target: 24, why: "in_band", active: true}]; }, async () => {
        for (const t of ["light", "dark"]) {
          document.documentElement.dataset.theme = t;
          const cs = getComputedStyle(document.documentElement), m = $(".metric.temp");
          const probe = h("span", {style: "color:var(--ok)"}); document.body.append(probe);
          try {
            const verde = getComputedStyle(probe).color;
            assert(cs.getPropertyValue("--ok").trim() !== cs.getPropertyValue("--accent").trim(), "ok sigue al acento");
            assert(getComputedStyle($(".valor", m)).color === verde && getComputedStyle($(".estado-metrica", m)).color === verde, "falta el verde de estado en " + t);
            assert(getComputedStyle(m).borderLeftColor !== verde, "el borde tomó el verde de estado en " + t);
            assert(getComputedStyle($("#frescura")).color === verde, "En vivo cambió de color con el acento");
          } finally { probe.remove(); }
        }
      }, "estado", {controllers: {controllers: [{id: "t", variable: "temp", enabled: true, band: 1}]}});
    } finally {
      if (acento === null) localStorage.removeItem("cp-acento"); else localStorage.setItem("cp-acento", acento);
      if (tema === undefined) delete document.documentElement.dataset.theme; else document.documentElement.dataset.theme = tema;
      aplicarAcento(); aplicarTema();
    }
  });

  await test("Estado: Temperatura queda verde hasta un grado y Humedad usa la banda de VPD", async () => {
    const phases = {phases: [{name: "prueba", night: {temp: 24, vpd: 1}}]};
    const controllers = {controllers: [{id: "vpd", variable: "vpd", band: 0.2, enabled: true}]};
    for (const [temp, pasos, esperado] of [[23, 0.5, "ok"], [24.8, 0.5, "ok"], [25, 0.5, "ok"], [25.04, 0.5, "ok"], [25.1, 2, "warn"], [27.1, 4, "bad"]]) {
      const humedad = rhParaVpdHoja(temp, 1 - pasos * 0.1, 0);
      await conEstado((fx) => {
        fx.phase = "prueba"; fx.light.state = "off"; fx.leaf_offset_now = 0;
        fx.aire = {...fx.aire, enabled: true, idle: "", target: 24, setpoint: 23};
        fx.controllers = [{id: "vpd", variable: "vpd", value: 1 - pasos * 0.1, target: 1, why: "in_band"}];
        fx.sensors = [{key: "clima/temp", value: temp, age_s: 0}, {key: "clima/rh", value: humedad, age_s: 0}];
      }, async () => {
        for (const variable of ["temp", "rh"]) {
          const m = $(".metric." + variable);
          assert(m.dataset.estado === esperado, variable + ": " + m.dataset.estado + " en vez de " + esperado);
          assert(getComputedStyle($(".valor", m)).color !== getComputedStyle($(".big", m)).color, variable + ": cifra sin color");
          assert(!$(".estado-metrica", m), variable + ": apareció un chip de ambiente");
        }
      }, "estado", {phases, controllers});
    }
  });

  // "En objetivo hoy" (today de GET /controllers) y el aviso de hoja mojada (leaf_wet_min de /state).
  const d2BandaRh = (today, verificar) => conEstado((fx) => {
    fx.phase = "prueba"; fx.light.state = "on";
    fx.sensors = [{key: "clima/rh", value: 60, age_s: 2}];
    fx.controllers = [{id: "hr", variable: "rh", value: 60, target: 60, why: "in_band", active: true}];
  }, async () => verificar($$(".objetivo-hoy[data-en-banda] .en-banda-fila[data-variable='rh']").map((el) => el.textContent.replace(/ /g, " "))), "estado", {
    phases: {phases: [{name: "prueba", day: {rh: 60}, night: {rh: 60}}]},
    controllers: {controllers: [{id: "hr", variable: "rh", enabled: true, targets: [{phase: "prueba", day: 60, night: 60}], today}]}
  });

  const d2BandaControl = async (today, verificar) => {
    const [primero] = (await get("controllers")).controllers;
    await conEstado(() => {}, async () => {
      const card = $$("#app .card[data-control]").find((x) => x.dataset.control === primero.id);
      const linea = card && $("[data-en-banda]", card);
      verificar(linea ? linea.textContent.replace(/ /g, " ") : null);
    }, "controladores", {controllers: {controllers: [{...primero, today}]}});
  };

  await test("Estado: con datos del día, En objetivo hoy muestra día y noche en porcentaje", async () => {
    await d2BandaRh({day_in: 134, day_total: 200, night_in: 20, night_total: 80}, (lineas) => {
      // Cada franja es una fila «Humedad de día/de noche» con su porcentaje, en la tarjeta En objetivo hoy.
      assert(lineas.length === 2 && /^Humedad de día\s?67 %$/.test(lineas[0]) && /^Humedad de noche\s?25 %$/.test(lineas[1]), "líneas: " + lineas.join("|"));
    });
  });

  await test("Estado: una mitad sin total no se nombra y la otra sigue con su porcentaje", async () => {
    await d2BandaRh({day_in: 0, day_total: 0, night_in: 20, night_total: 80}, (lineas) => {
      assert(lineas.length === 1 && /^Humedad de noche\s?25 %$/.test(lineas[0]), "líneas: " + lineas.join("|"));
    });
  });

  await test("Control: con datos del día, la tarjeta muestra En objetivo hoy", async () => {
    await d2BandaControl({day_in: 134, day_total: 200, night_in: 20, night_total: 80}, (linea) => {
      assert(linea === "Hoy en objetivo: día 67 %, noche 25 %", "línea: " + linea);
    });
  });

  await test("Control: sin datos del día, la tarjeta no muestra la línea", async () => {
    await d2BandaControl({day_in: 0, day_total: 0, night_in: 0, night_total: 0}, (linea) => {
      assert(linea === null, "línea: " + linea);
    });
  });

  await test("Estado: leaf_wet_min > 0 avisa hoja mojada en amarillo", async () => {
    await conEstado((fx) => { fx.leaf_wet_min = 42; }, async () => {
      const aviso = $$(".notice").find((n) => n.textContent.includes("Hoja mojada"));
      assert(aviso && aviso.classList.contains("warning") && aviso.textContent.includes("Hoja mojada 42 min hoy (VPD de hoja ≤ 0)"), "aviso: " + (aviso ? aviso.className + " " + aviso.textContent : "no está"));
    });
  });

  await test("Estado: leaf_wet_min 0 no avisa hoja mojada", async () => {
    await conEstado((fx) => { fx.leaf_wet_min = 0; }, async () => {
      assert(!$$(".notice").some((n) => n.textContent.includes("Hoja mojada")), "avisa hoja mojada con leaf_wet_min 0");
    });
  });

  await test("diseño Estado: humedad reúne el control en una línea, sin nombre genérico ni objetivo duplicado", async () => {
    await conEstado((fx) => {
      fx.phase = "prueba"; fx.light.state = "on";
      fx.sensors = [{key: "clima/rh", value: 60, age_s: 2}];
      fx.controllers = [{id: "hr", variable: "rh", value: 60, target: 60, why: "in_band", active: true}];
    }, async () => {
      const m = $(".metric.rh"), pies = $$(".metric-foot", m).map((el) => el.textContent);
      // Opción B: el objetivo va una vez, pegado al número («Objetivo de día 60 %», sin flecha), y ningún pie lo repite.
      assert($$("[data-objetivo]", m).length === 1 && /^Objetivo de día 60\u00a0%$/.test($("[data-objetivo]", m).textContent)
        && !pies.some((s) => /Objetivo|→/.test(s)), "el control se repite: " + pies.join("|"));
      assert(!pies.includes("Humedad"), "queda el nombre genérico suelto");
    }, "estado", {
      phases: {phases: [{name: "prueba", day: {rh: 60}, night: {rh: 60}}]},
      controllers: {controllers: [{id: "hr", variable: "rh", enabled: true, targets: [{phase: "prueba", day: 60, night: 60}]}]}
    });
  });

  await test("diseño Estado: la etiqueta informa y abre; la fila abierta trae ON/AUTO/OFF (riego no) y sólo el selector manda", async () => {
    const outputs = [
      salidaDiseno("diseno/deshumidificador", {on: true, observed: true}),
      salidaDiseno("diseno/aire", {climate: true}),
      salidaDiseno("diseno/co2", {on: true, observed: true, manual: true, manual_remaining_s: 300}),
      salidaDiseno("diseno/bomba", {manual: true}),
      salidaDiseno("diseno/zona1")
    ];
    const links = outputs.map((o) => ({key: o.key, role: o.key.endsWith("/co2") ? "co2_valvula" : variableDe(o.key)}));
    salidasAbiertas.clear();
    await conSalidasDiseno(outputs, links, async (fx, ordenes) => {
      // La pastilla dice Prendido/Apagado (o Prendida/Apagada); el modo (AUTO, ON, OFF) está en el selector de la fila abierta.
      for (const [key, esperado, modo] of [["diseno/deshumidificador", "Prendido", "AUTO"], ["diseno/aire", "Apagado", "AUTO"], ["diseno/co2", "Prendido", "ON"], ["diseno/bomba", "Apagada", "OFF"], ["diseno/zona1", "Apagada", "AUTO"]]) {
        const fila = salida(key), d = $("details.salida", fila), etiqueta = $("summary [data-salida-estado]", d);
        assert(etiqueta?.tagName === "SPAN" && etiqueta.textContent === esperado && !etiqueta.hasAttribute("role"), key + ": etiqueta " + etiqueta?.textContent);
        if (modo === "AUTO") assert(!$("summary .salida-aviso", d), key + ": muestra un ícono sin alerta");
        const modos = $$(".selector-salida button", d).map((b) => b.dataset.modo).join(",");
        const riego = key === "diseno/bomba" || key === "diseno/zona1";
        assert(riego ? !$("button:not([data-mover-salida]),input,select,textarea", d) : modos === "ON,AUTO,OFF", key + ": selector " + (modos || "ausente"));
        if (!riego) assert($(".selector-salida button[aria-pressed='true']", d)?.dataset.modo === modo, key + ": marca otro modo");
        if (!riego) assert($$(".selector-salida button", d).map((b) => b.textContent).join(",") === "ON,AUTO,OFF", key + ": rótulos " + $$(".selector-salida button", d).map((b) => b.textContent).join(","));
        if (!riego) assert(!$(".nota-manual", d), key + ": la portada repite la nota del plazo");
        assert(!$(".causa", $("summary", d)) && !$(".chip.manual", $("summary", d)), "la descripción se filtra a la fila");
        await clic(etiqueta);
        const link = $("a.salida-equipo", d);
        assert(link?.getAttribute("href") === "#dispositivos?salida=" + encodeURIComponent(key), key + ": no enlaza a la salida en Equipos");
      }
      assert(ordenes.length === 0, "tocar una etiqueta/abrir filas mandó una orden: " + JSON.stringify(ordenes));
      await clic($(".selector-salida button[data-modo='OFF']", salida("diseno/deshumidificador")));
      await until(() => ordenes.length === 1, "la orden del OFF");
      assert(ordenes[0].path === "manual" && ordenes[0].body.output === "diseno/deshumidificador" && ordenes[0].body.on === false, "OFF mandó: " + JSON.stringify(ordenes));
      ordenes.length = 0;
      fx.irrigation = {...fx.irrigation, running: true, stage: "pumping", zone: 1, queue: []}; await abrir("estado");
      for (const key of ["diseno/bomba", "diseno/zona1"]) {
        const fila = salida(key);
        assert($("summary [data-salida-estado]", fila) && !$("button:not([data-mover-salida]),input,select,textarea", $("details.salida", fila)), "riego activo agrega controles a " + key);
      }
      assert(ordenes.length === 0, "las filas de riego mandaron una orden");
    });
  });

  await test("Estado: un aviso de arriba se cierra con la cruz, sigue cerrado al refrescar y vuelve si se va y reaparece", async () => {
    localStorage.removeItem("cp:avisos-cerrados");
    try {
      await conEstado((fx) => { fx.leaf_wet_min = 42; }, async (fx) => {
        const hoja = () => $$(".salud .notice").find((n) => n.textContent.includes("Hoja mojada"));
        assert(hoja(), "no está el aviso");
        await clic($("button[data-cerrar-aviso]", hoja()));
        await until(() => !hoja(), "el aviso no se cerró");
        await abrir("estado");
        assert(!hoja(), "volvió al refrescar");
        fx.leaf_wet_min = 0; await abrir("estado");
        fx.leaf_wet_min = 42; await abrir("estado");
        assert(hoja(), "un aviso que se fue y volvió quedó cerrado");
      });
    } finally { localStorage.removeItem("cp:avisos-cerrados"); }
  });

  await test("Estado: cada salida se deja a la vista o se manda a Más salidas, y la elección sobrevive al refresco", async () => {
    const outputs = [salidaDiseno("diseno/deshumidificador", {on: true, observed: true}), salidaDiseno("diseno/aire", {on: true, observed: null})];
    await conSalidasDiseno(outputs, [], async (fx) => {
      const prefsKey = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(String(fx.room || "cuarto"));
      const antes = localStorage.getItem(prefsKey);
      try {
        localStorage.removeItem(prefsKey); await abrir("estado");
        const enMas = (key) => !!$$("#app details.salida").find((d) => d.dataset.key === key)?.closest("details.salidas-normales");
        assert(enMas("diseno/deshumidificador") && !enMas("diseno/aire"), "sin elegir, arriba no van las que tienen algo");
        await clic($("[data-mover-salida='vista']", salida("diseno/deshumidificador")));
        await until(() => !enMas("diseno/deshumidificador"), "no subió a la vista");
        await clic($("[data-mover-salida='mas']", salida("diseno/aire")));
        await until(() => enMas("diseno/aire"), "la que tiene un problema no bajó a Más salidas");
        await abrir("estado");
        assert(!enMas("diseno/deshumidificador") && enMas("diseno/aire"), "la elección no sobrevivió al refresco");
      } finally { if (antes === null) localStorage.removeItem(prefsKey); else localStorage.setItem(prefsKey, antes); }
    });
  });

  await test("Estado: una salida «No la uso» no se lista salvo que esté prendida o en manual", async () => {
    const links = [
      {entity: "switch/Salida 10", key: "diseno/salida_10", role: "", apagar_sin_dueno: true},
      {entity: "switch/Salida 9", key: "diseno/salida_9", role: "", apagar_sin_dueno: true},
      {entity: "switch/Salida 12", key: "diseno/salida_12", role: "", apagar_sin_dueno: true, label: "Ventiladores"},
      {entity: "switch/Salida 5", key: "diseno/salida_5", role: "deshumidificador", apagar_sin_dueno: true}];
    const outputs = [salidaDiseno("diseno/salida_10"), salidaDiseno("diseno/salida_9", {on: true, observed: true}),
      salidaDiseno("diseno/salida_12"), salidaDiseno("diseno/salida_5")];
    await conSalidasDiseno(outputs, links, async () => {
      await abrir("estado");
      assert(!salida("diseno/salida_10"), "la salida «No la uso» apagada se listó");
      assert(salida("diseno/salida_9"), "la salida «No la uso» prendida no se listó");
      assert(salida("diseno/salida_12") && salida("diseno/salida_5"), "se escondió una salida con nombre o con rol");
    });
  });

  await test("Estado: la alimentación de una luz regulable no se lista y la luz tiene un slider que manda ON a ese nivel", async () => {
    const outputs = [salidaDiseno("diseno/lamparas", {on: true, observed: true}),
      salidaDiseno("diseno/luces_dim", {on: true, observed: true, dimmable: true, reported: {on: true, level: 60}})];
    await conSalidasDiseno(outputs, [], async (fx, ordenes) => {
      fx.light = {...(fx.light || {}), power: {key: "diseno/lamparas", maintenance: false}};
      await abrir("estado");
      assert(!salida("diseno/lamparas"), "la alimentación sigue en la lista de salidas");
      const r = $("input[type=range][data-nivel-salida='diseno/luces_dim']", salida("diseno/luces_dim"));
      assert(r && r.value === "60", "falta el slider o no arranca en el nivel reportado: " + r?.value);
      r.value = "35"; r.dispatchEvent(new Event("input", {bubbles: true})); r.dispatchEvent(new Event("change", {bubbles: true}));
      await until(() => ordenes.some((x) => x.path === "manual"), "el slider no mandó la orden");
      const b = ordenes.find((x) => x.path === "manual").body;
      assert(b.output === "diseno/luces_dim" && b.on === true && b.level === 35 && b.minutes === 30, "orden del slider (la luz regulable conserva 30 min de fábrica): " + JSON.stringify(b));
    });
  });

  await test("Estado: AUTO elegido va siempre verde, también con la salida apagada o sin respuesta; OFF a mano, rojo", async () => {
    const outputs = [salidaDiseno("diseno/a", {on: true, observed: true}), salidaDiseno("diseno/b", {on: false, observed: false}),
      salidaDiseno("diseno/c", {on: false, observed: false, manual: true, owner: "manual", manual_cmd: {on: false}}), salidaDiseno("diseno/d", {on: false, observed: null})];
    // Un lugar violeta: el verde no puede salir del color del lugar.
    const raiz = document.documentElement, accentPrevio = raiz.style.getPropertyValue("--accent");
    raiz.style.setProperty("--accent", "#7b3fc4");
    try {
      await conSalidasDiseno(outputs, [], async () => {
        const tinta = (v) => { const x = h("span", {style: "color:var(" + v + ")"}); document.body.append(x); const c = getComputedStyle(x).color; x.remove(); return c; };
        const verde = tinta("--ok"), rojo = tinta("--danger");
        const elegido = (key) => { const b = $(".selector-salida button[aria-pressed=true]", salida(key)); return b?.dataset.modo + " " + (b && getComputedStyle(b).color); };
        assert(verde !== rojo && verde !== tinta("--accent"), "el tema no distingue verde, rojo y el color del lugar");
        assert(elegido("diseno/a") === "AUTO " + verde, "AUTO prendida: " + elegido("diseno/a"));
        assert(elegido("diseno/b") === "AUTO " + verde, "AUTO apagada: " + elegido("diseno/b"));
        assert(elegido("diseno/d") === "AUTO " + verde, "AUTO sin respuesta: " + elegido("diseno/d"));
        assert(elegido("diseno/c") === "OFF " + rojo, "OFF manual: " + elegido("diseno/c"));
      });
    } finally { if (accentPrevio) raiz.style.setProperty("--accent", accentPrevio); else raiz.style.removeProperty("--accent"); }
  });

  await test("Estado: «Cambiar duración» dice el plazo del próximo ON/OFF (sin plazo de fábrica, 30 min si el manual vigente vence)", async () => {
    const outputs = [salidaDiseno("diseno/a", {on: true, observed: true}),
      salidaDiseno("diseno/b", {on: true, observed: true, manual: true, owner: "manual", manual_cmd: {on: true}, manual_remaining_s: 600}),
      salidaDiseno("diseno/c", {on: false, observed: false, manual: true, owner: "manual", manual_cmd: {on: false}, manual_remaining_s: null})];
    await conSalidasDiseno(outputs, [], async () => {
      const plazo = (key) => $("details.campos-manual summary .plazo-sum", salida(key))?.textContent;
      assert(plazo("diseno/a") === " · sin plazo", "de fábrica: " + plazo("diseno/a"));
      assert(plazo("diseno/b") === " · " + dur(1800), "manual con vencimiento: " + plazo("diseno/b"));
      assert(plazo("diseno/c") === " · sin plazo", "manual sin vencimiento: " + plazo("diseno/c"));
      const forever = $("details.campos-manual input[type=checkbox]", salida("diseno/a"));
      forever.checked = false; forever.dispatchEvent(new Event("change", {bubbles: true}));
      assert(plazo("diseno/a") === " · " + dur(1800), "al destildar «sin plazo»: " + plazo("diseno/a"));
      const mins = $("details.campos-manual input[type=number]", salida("diseno/a"));
      mins.value = "45"; mins.dispatchEvent(new Event("input", {bubbles: true}));
      assert(plazo("diseno/a") === " · " + dur(2700), "tras cambiar a 45: " + plazo("diseno/a"));
    });
  });

  await test("diseño Estado: manual y alertas conservan su ícono y descripción al abrir", async () => {
    const casos = [
      {on: true, observed: true, manual: true, manual_remaining_s: 60, owner: "manual", cause: "manual", since_s: 3},
      {on: true, observed: null}, {on: true, observed: false},
      {on: true, observed: true, climate: true, effective_command: {on: true, mode: "cool", temp: 24}, reported: {on: true, mode: "heat", temp: 24}},
      {on: true, observed: true, climate: true, effective_command: {on: true, mode: "cool", temp: 24}, reported: {on: true, mode: "cool", temp: null}}
    ];
    for (const [i, extra] of casos.entries()) await conSalidasDiseno([salidaDiseno("diseno/aire", extra)], [], async (fx, ordenes) => {
      const fila = salida("diseno/aire"), d = $("details.salida", fila), ic = $("summary .salida-aviso", d);
      // El ícono dice el problema de evidenciaSalida, el mismo de Equipos (sin estado, el preciso).
      const esperado = ["Manual", "Salida: sin estado reportado", "Estado reportado distinto de la orden", "Configuración distinta", "Sin confirmar"][i];
      assert(ic?.getAttribute("aria-label") === esperado, "ícono: " + ic?.getAttribute("aria-label"));
      assert($("svg", ic).innerHTML === icono(i === 0 ? "mano" : "alerta").innerHTML, "el ícono no es mano/triángulo");
      // El manual dice su plazo; las alertas conservan la pastilla. En Estado ninguna lleva causa.
      // El plazo del manual va una sola vez, en la línea del manual (junto a la fila), no en un
      // chip adentro de la fila abierta.
      const lineaManual = $("[data-salida-manual] .cuenta", fila);
      assert(i === 0 ? lineaManual && !$(".chip.manual", d) && !$(".causa", d) && !$$(".detalle .pill", d).some((p) => !p.closest(".manual-confirmacion")) : $(".detalle .pill", d) && !$(".causa", d), "perdió el detalle de estado o volvió la causa");
      if (i === 0) assert(d.classList.contains("por-vencer") && /Quedan/.test(lineaManual.innerText), "perdió tiempo manual/aviso");
      assert(ordenes.length === 0, "abrir la descripción envía órdenes");
      assert($$(".selector-salida button", d).length === 3, "la fila abierta no trae el selector ON/AUTO/OFF");
    });
  });

  await test("diseño Estado: el enlace a Equipos abre y enfoca la entidad exacta, incluido el aire", async () => {
    const key = "diseno/aire salón", entity = "climate/Aire";
    const device = {id: "diseno", kind: "potencia", driver: "esphome", host: "127.0.0.1", status: "online", cp_node: false,
      seen: [entity], settings: [], links: [{entity, key, role: "aire"}]};
    const f0 = window.fetch, ordenes = [];
    window.fetch = (u, opts = {}) => opts.method === "POST" && /\/cp\/api\/(manual|auto|irrigate)/.test(String(u))
      ? (ordenes.push(String(u)), Promise.resolve(new Response('{"ok":true}'))) : f0(u, opts);
    try {
      await conEstado((fx) => { fx.outputs = [salidaDiseno(key, {climate: true})]; fx.controllers = []; }, async () => {
        const fila = salida(key), link = $("a.salida-equipo", fila);
        assert(link.getAttribute("href") === "#dispositivos?salida=" + encodeURIComponent(key), "el enlace pierde la clave");
        await clic(link);
        await until(() => $("#app").dataset.pantalla === "dispositivos" && $$("#app [data-output-key]").some((el) => el.dataset.outputKey === key), "la salida en Equipos");
        const destino = $$("#app [data-output-key]").find((el) => el.dataset.outputKey === key);
        assert(destino.dataset.entidad === entity && destino.closest("details").open && visible(destino), "el enlace no abre la entidad correspondiente");
        assert(document.activeElement === destino && destino.getAttribute("tabindex") === "-1", "no enfoca el destino");
        assert(ordenes.length === 0, "navegar a Equipos mandó órdenes");
      }, "estado", {devices: {devices: [device]}, controllers: {controllers: []}});
    } finally { window.fetch = f0; }
  });

  await test("diseño Estado: la fase avisa sólo si la luz se aparta del horario o no está confirmada", async () => {
    const phases = {phases: [{name: "prueba", lights_on: "06:00", light_minutes: 720, day: {}, night: {}}]};
    for (const [extra, modo, esperado] of [[{}, "schedule", null], [{on: false, observed: false, manual: true}, "schedule", "Luces en manual"],
      [{}, "sensor", "Luces por sensor"], [{observed: false}, "schedule", "Luces sin respuesta"], [{observed: null}, "schedule", "Luces sin confirmar"]]) {
      await conEstado((fx) => {
        fx.phase = "prueba"; fx.time = {valid: true, local: "2026-10-14 12:00:00", epoch: 1791979200};
        fx.light = {...fx.light, mode: modo, state: "on"};
        fx.outputs = [salidaDiseno("diseno/luz", {on: true, observed: true, ...extra})];
      }, async () => {
        const chip = $(".phase-card .luz-aviso");
        assert(esperado ? chip?.textContent === esperado : !chip, "aviso de luz: " + (chip?.textContent || "ninguno"));
      }, "estado", {phases, devices: {devices: [{id: "diseno", links: [{key: "diseno/luz", role: "luz"}]}]}});
    }
  });

  await test("CO₂ estado: ppm grande y objetivo vivo del controlador, en lugar de Luces", async () => {
    // Las dos etiquetas dependen de luces, no del horario real de esta corrida.
    for (const [light, objetivo] of [["on", "Objetivo de día 1000\u00a0ppm"], ["off", "Objetivo de día 1000\u00a0ppm"]]) await conEstado((fx) => {
      sinCo2(fx);
      fx.light.state = light;
      fx.sensors.push({key: "clima/co2", value: 650, age_s: 2});
      fx.controllers.push(co2Vivo());
    }, async () => {
      const m = $(".metrics .metric.co2");
      assert(m && visible(m) && $$(".metrics .metric").length === 4 && !$(".metric.light"), "CO₂ tiene que reemplazar a Luces");
      assert($(".big .valor", m).textContent === "812\u00a0ppm", "no usa el valor del controlador: " + m.innerText);
      assert(parseFloat(getComputedStyle($(".big", m)).fontSize) >= 26, "ppm demasiado chico");
      // «Inyectando» ya no va en la tarjeta del CO₂: es la fila de Equipos.
      assert(m.textContent.includes(objetivo) && !/Inyectando/.test(m.textContent) && $$(".salida-sub").some((el) => /inyectando/.test(el.textContent)), "objetivo/acción: " + m.textContent);
      assert(document.documentElement.scrollWidth <= innerWidth, "CO₂ provoca scroll horizontal");
    });
  });

  await test("CO₂ estado: sensor solo o controlador solo alcanzan para mostrar la tarjeta", async () => {
    await conEstado((fx) => { sinCo2(fx); fx.sensors.push({key: "gas/co2", value: 901.6, age_s: 2}); }, async () => {
      const m = $(".metric.co2");
      assert(m && /902\u00a0ppm/.test(m.innerText) && /Sin objetivo/.test(m.innerText) && /Sólo lectura/.test(m.innerText), "sensor solo: " + (m && m.innerText));
    });
    await conEstado((fx) => { sinCo2(fx); fx.controllers.push(co2Vivo()); }, async () => {
      assert(/812\u00a0ppm/.test($(".metric.co2").innerText), "el controlador sin sensor listado no aparece");
    });
  });

  await test("CO₂ estado: mezcla, luces, extractor y demás causas se entienden en castellano", async () => {
    const casos = [
      // co2_lights_off no va acá: ahora es el chip «Pausado» de .fila-estado, lo cubre el test de luces apagadas.
      ["co2_wait", true, "Mezclando"],
      ["co2_exhaust", false, "Frenado por extractor"], ["in_band", true, "En objetivo"],
      ["disabled", false, "Ambiente apagado"], ["no_target", false, "Sin objetivo"], ["bad_band", false, "Banda inválida"]
    ];
    for (const [why, active, texto] of casos) {
      await conEstado((fx) => {
        sinCo2(fx); fx.light.state = "on";
        fx.controllers.push(co2Vivo({why, active, value: why === "in_band" ? 1000 : 812.4, target: why === "no_target" ? undefined : 1000}));
      }, async () => {
        const m = $(".metric.co2");
        // «Mezclando» va a la fila de Equipos, no a la tarjeta del CO₂.
        const enFila = texto === "Mezclando" && $$(".salida-sub").some((el) => /mezclando/.test(el.textContent));
        assert(m && (m.innerText.includes(texto) || enFila), why + ": " + (m && m.innerText));
        assert(!/co2_|in_band|disabled|no_target|bad_band/.test(m.innerText), "causa cruda: " + m.innerText);
      }, "estado", {phases: {phases: []}, controllers: {controllers: [{id: "gas", variable: "co2", enabled: why !== "disabled", band: why === "bad_band" ? 0 : 100}]}});
    }
  });

  await test("CO₂ estado: atajo con CO₂ apagado prevalece sobre demanda y no confunde activo con inyectando", async () => {
    await conEstado((fx) => { sinCo2(fx); fx.controllers.push(co2Vivo()); fx.shortcut = {active: true, id: "presencia", name: "Estoy en la sala", actions: [{target: "co2", do: "off"}]}; }, async () => {
      const txt = $(".metric.co2").innerText;
      assert(/Frenado por Estoy en la sala/.test(txt) && !/Inyectando/.test(txt), "atajo: " + txt);
    });
    await conEstado((fx) => { sinCo2(fx); fx.controllers.push(co2Vivo({why: "co2_wait"})); }, async () => {
      assert(!/Inyectando/.test($(".metric.co2").innerText), "active también vale durante la mezcla");
    });
  });

  await test("CO₂ estado: sin lectura no muestra un valor viejo ni números inválidos", async () => {
    await conEstado((fx) => {
      sinCo2(fx); fx.sensors.push({key: "clima/co2", value: 700, age_s: 2});
      fx.controllers.push(co2Vivo({no_data: true, active: false, why: "no_data", value: null}));
    }, async () => {
      const m = $(".metric.co2");
      assert(!$(".big .valor", m) && !/\bahora\b/.test(m.innerText) && /Sin lectura/.test(m.innerText), "fuente sin dato: " + m.innerText);
    });
    for (const value of [null, "n/a"]) await conEstado((fx) => {
      sinCo2(fx); fx.sensors.push({key: "clima/co2", value, age_s: 400});
    }, async () => {
      const m = $(".metric.co2");
      assert(!$(".big .valor", m) && !/\bahora\b/.test(m.innerText) && /Sin lectura/.test(m.innerText), "sensor inválido: " + m.innerText);
      assert(!/NaN|undefined|null/.test(m.innerText), "número roto: " + m.innerText);
    });
  });

  await test("mediciones: si el punto clima publica la variable y se queda sin dato, no se muestra otro punto", async () => {
    await conEstado((fx) => {
      fx.controllers = [];
      fx.sensors = [{key: "clima/temp", value: null, age_s: 400}, {key: "clima/rh", value: 55, age_s: 2}, {key: "clima3/temp", value: 31.7, age_s: 2}];
    }, async () => {
      const m = $(".metric.temp");
      assert(!$(".big .valor", m) && !/\bahora\b/.test(m.innerText) && /Sin lectura/.test(m.innerText), "tomó otro punto: " + m.innerText);
      assert(/55/.test($(".big", $(".metric.rh")).textContent), "humedad del principal: " + $(".metric.rh").innerText);
    });
  });

  await test("CO₂ estado: sin sensor ni controlador no hay tarjeta aunque exista la válvula", async () => {
    await conEstado(sinCo2, async (fx) => {
      assert(fx.outputs.some((o) => o.key === "potencia/co2"), "el caso no incluye la salida de CO₂");
      assert(!$(".metric.co2") && $$(".metrics .metric").length === 3 && $(".metric.vpd.wide"), "CO₂ aparece sin sensor/controlador");
    });
  });

  // ---- el uso de 24 h no es un sensor vencido ----
  await test("estado: un <salida>_duty sin valor no figura como sensor vencido", async () => {
    await conEstado((fx) => { fx.sensors.push({key: "potencia/deshumidificador_duty", value: null, age_s: 3});
      fx.outputs = fx.outputs.map((o) => (o.key === "potencia/deshumidificador" ? {...o, duty_24h: {day: {on_s: 0, covered_s: 0, pct: null}, night: {on_s: 0, covered_s: 0, pct: null}}} : o)); }, async () => {
      assert(!$("#app").innerText.includes("_duty"), "sigue apareciendo una clave _duty");
      const sensores = sensoresAbiertos();
      assert(sensores && !/vencido/.test(sensores.innerText), "hay un vencido en Sensores");
      assert(!$("[data-uso-24h]", salida("potencia/deshumidificador")), "muestra uso 24\u00a0h sin tener valor");
    });
  });

  // uso 24 h de outputs[].duty_24h (master): d\u00eda y noche por separado; el sensor <salida>_duty no se muestra.
  const dutyDiaNoche = {day: {on_s: 1440, covered_s: 3600, pct: 40}, night: {on_s: 864, covered_s: 7200, pct: 12}, unknown: {on_s: 0, covered_s: 0, pct: null}};

  await test("estado: un <salida>_duty con valor no figura entre los sensores y el uso 24 h sale de outputs[].duty_24h", async () => {
    await conEstado((fx) => { fx.sensors = fx.sensors.filter((x) => x.key !== "potencia/deshumidificador_duty");
      fx.sensors.push({key: "potencia/deshumidificador_duty", value: 37.5, age_s: 1});
      fx.outputs = fx.outputs.map((o) => (o.key === "potencia/deshumidificador" ? {...o, duty_24h: dutyDiaNoche} : o)); }, async () => {
      assert(!sensoresAbiertos().innerText.includes("_duty"), "el _duty sigue entre los sensores");
      const txt = salida("potencia/deshumidificador").innerText;
      // En Estado van barras día/noche como las del clima, no el texto.
      const barras = $$("[data-uso-24h] .barra-banda", salida("potencia/deshumidificador")).map((b) => b.getAttribute("aria-valuenow")).join(",");
      assert(barras === "40,12", "las barras de uso no son día 40 y noche 12: " + barras);
      assert(!/uso 24\u00a0h d/.test(txt) && !/38\u00a0%/.test(txt), "sigue el texto de uso o el 38 % del sensor _duty: " + txt);
    });
  });

  await test("estado: los arranques no figuran en Estado; el «hace» va en la segunda línea de la salida", async () => {
    await conEstado((fx) => {
      fx.sensors.push({key: "potencia/deshumidificador_duty", value: 37.5, age_s: 1});
      fx.outputs = fx.outputs.map((o) => (o.key === "potencia/deshumidificador" ? {...o, owner: "controlador", since_s: 360, starts_today: 3, duty_24h: dutyDiaNoche} : o));
    }, async () => {
      const d = salida("potencia/deshumidificador"), txt = d.innerText;
      assert(!/arranques/i.test(txt), "Estado muestra arranques: " + txt);
      const sub = $(".salida-sub", d)?.textContent || "";
      assert(/automático/.test(sub) && /hace 6\u00a0min$/.test(sub), "la segunda línea no dice desde cuándo rige la orden: " + sub);
    });
  });

  await test("estado: un tramo con menos de 1 h medida no dibuja su barra", async () => {
    await conEstado((fx) => {
      fx.outputs = fx.outputs.map((o) => (o.key === "potencia/deshumidificador" ? {...o, duty_24h: {...dutyDiaNoche, night: {on_s: 600, covered_s: 600, pct: 100}}} : o));
    }, async () => {
      const barras = $$("[data-uso-24h] .barra-banda", salida("potencia/deshumidificador")).map((b) => b.getAttribute("aria-valuenow")).join(",");
      assert(barras === "40", "con la noche a 10 min medidos tendría que quedar sólo el día: " + barras);
      assert($("[data-uso-24h] .en-banda-fila", salida("potencia/deshumidificador")).title.match(/^sobre 1(,0)? h medidas$/), "el día no dice cuánto se midió");
    });
  });

  // ---- flecha de tendencia en T, HR, VPD y CO\u2082: pendiente de Theil-Sen de los \u00faltimos 15 min, con hist\u00e9resis.
  // El historial del master (6 h, baldes de 1 min) da la ventana al entrar.
  // serie(clave, m) devuelve el promedio del balde m minutos atr\u00e1s (null = sin balde); la respuesta usa la forma de /cp/api/history.
  const conHistorial = async (serie, fn) => {
    const f0 = window.fetch, hasta = Math.floor(Date.now() / 1000);
    window.fetch = (u, o) => {
      const url = new URL(String(u), location.href);
      if (!url.pathname.endsWith("/cp/api/history")) return f0(u, o);
      const series = Object.fromEntries((url.searchParams.get("keys") || "").split(",").map((k) => [k,
        Array.from({length: 18}, (_, m) => [hasta - 60 * m - 60, serie(k, m)]).filter(([, v]) => v !== null)]));
      return Promise.resolve(new Response(JSON.stringify({from: hasta - 21600, to: hasta, bucket_s: 60, series}), {status: 200, headers: {"Content-Type": "application/json"}}));
    };
    try { await fn(); } finally { window.fetch = f0; }
  };

  const conT = (serie, valor, fn) => conHistorial(serie, () => conEstado((fx) => { fx.sensors = fx.sensors.filter((x) => x.key !== "clima/temp");
    fx.sensors.push({key: "clima/temp", value: valor, age_s: 1}); }, fn));

  await test("estado: T que sube 6 \u00b0C/h lleva flecha \u2191 con aria-label subiendo y la tasa en el title", async () => {
    await conT((k, m) => k === "clima/temp" ? 24 - 0.1 * m : null, 24, async () => {
      const flecha = document.querySelector(".metric.temp .tendencia");
      assert(flecha && flecha.textContent === "\u2191" && flecha.getAttribute("aria-label") === "subiendo", "no hay flecha subiendo en T: " + (flecha ? flecha.outerHTML : "ninguna"));
      assert(/^Subiendo [56](,\d)?\u00a0\u00b0C\/h$/.test(flecha.title), "title sin la tasa: " + flecha.title);
    });
  });

  await test("estado: T que sube 0,8 \u00b0C/h, bajo el umbral de 1,2 \u00b0C/h, no lleva flecha", async () => {
    await conT((k, m) => k === "clima/temp" ? 24 - 0.8 * m / 60 : null, 24, async () => {
      assert(document.querySelector(".metric.temp") && !document.querySelector(".metric.temp .tendencia"), "hay flecha con 0,8 \u00b0C/h");
    });
  });

  await test("estado: T que cicla \u00b10,4 \u00b0C cada 6 min (el control) no lleva flecha", async () => {
    const tri = (m) => { const f = (m / 6) % 1; return f < 0.5 ? 4 * f - 1 : 3 - 4 * f; };
    await conT((k, m) => k === "clima/temp" ? 24 + 0.4 * tri(m) : null, 23.6, async () => {
      assert(document.querySelector(".metric.temp") && !document.querySelector(".metric.temp .tendencia"), "el ciclado del control dio flecha: " + document.querySelector(".metric.temp .tendencia")?.outerHTML);
    });
  });

  await test("estado: CO\u2082 que baja 400 ppm/h lleva flecha \u2193 con aria-label bajando", async () => {
    await conHistorial((k, m) => k === "clima/co2" ? 800 + 400 * m / 60 : null, () => conEstado((fx) => { fx.sensors = fx.sensors.filter((x) => x.key !== "clima/co2");
      fx.sensors.push({key: "clima/co2", value: 800, age_s: 1}); }, async () => {
      const flecha = document.querySelector(".metric.co2 .tendencia");
      assert(flecha && flecha.textContent === "\u2193" && flecha.getAttribute("aria-label") === "bajando", "no hay flecha bajando en CO\u2082: " + (flecha ? flecha.outerHTML : "ninguna"));
    }));
  });

  await test("estado: con hist\u00e9resis, 1 \u00b0C/h no prende la flecha pero sostiene una que ya estaba; 0,5 \u00b0C/h la apaga", async () => {
    const ahora = 1e12, rampa = (porHora) => Array.from({length: 15}, (_, m) => ({t: ahora - 60000 * m - 30000, v: 24 - porHora * m / 60}));
    assert(tendenciaDe(rampa(1), "temp", ahora)?.sentido === null, "1 \u00b0C/h prendi\u00f3 la flecha desde cero");
    assert(tendenciaDe(rampa(1), "temp", ahora, {sentido: "subiendo"})?.sentido === "subiendo", "1 \u00b0C/h apag\u00f3 una flecha que ya estaba");
    assert(tendenciaDe(rampa(0.5), "temp", ahora, {sentido: "subiendo"})?.sentido === null, "0,5 \u00b0C/h no apag\u00f3 la flecha");
    assert(tendenciaDe(rampa(-1), "temp", ahora, {sentido: "subiendo"})?.sentido === null, "bajando 1 \u00b0C/h dej\u00f3 la flecha subiendo");
  });

  await test("estado: un minuto con lectura absurda no da flecha (mediana de pendientes)", async () => {
    const ahora = 1e12, puntos = Array.from({length: 15}, (_, m) => ({t: ahora - 60000 * m - 30000, v: m === 1 ? 40 : 24}));
    assert(tendenciaDe(puntos, "temp", ahora)?.sentido === null, "una lectura de 40 \u00b0C dio flecha");
    assert(tendenciaDe(puntos.slice(0, 4), "temp", ahora) === null, "con 4 minutos hubo tendencia");
  });

  const alertaSensorVencido = (key) => ({key: "sin-lectura:" + key, text: "Sensor sin lectura hace 10 min", age_s: 1});
  await test("estado: Más mediciones usa el estado de /alerts para distinguir vencido de sin lectura", async () => {
    const key = "clima9/clima/temp";
    const alerta = alertaSensorVencido(key);
    for (const [lectura, value] of [[undefined, null], [{...alerta, dismissed: true}, null], [alerta, null], [alerta, 24.2]]) {
      const vencido = lectura === alerta;
      await conEstado((fx) => { fx.sensors = fx.sensors.filter((x) => x.value !== null).concat({key, value, age_s: 999}); }, async () => {
        const card = sensoresAbiertos(), cabecera = $("summary", card), marca = $(".marca-problema", cabecera);
        assert(marca.hidden === !vencido, "el rojo no coincide con /alerts");
        assert(vencido ? /Un sensor vencido/.test(cabecera.textContent) : /1 sin lectura/.test(cabecera.textContent), cabecera.textContent);
        assert(vencido ? !!$(".pill.bad", card) : !$(".pill.bad", card), "la fila no usa el mismo aviso que el resumen");
      }, "estado", {alerts: {active: lectura ? [lectura] : [], history: []}});
    }
  });

  await test("estado: Avisos va después de Salidas en celular; en PC las tarjetas conservan su alto y Más mediciones usa columnas", async () => {
    await abrir("estado");
    const [salidas, avisos] = await until(() => { const s = $('[data-portada="salidas"]'), a = $('[data-portada="avisos"]'); return s && a && [s, a]; }, "Salidas y Avisos");
    const s = salidas.getBoundingClientRect(), a = avisos.getBoundingClientRect(), riego = $('[data-portada="riego"]')?.getBoundingClientRect();
    assert(a.top >= s.bottom && (!riego || riego.top >= a.bottom), "en celular el orden es Salidas, Avisos, Riego");
    const marco = document.createElement("iframe");
    marco.style.cssText = "position:fixed;left:0;top:0;width:1280px;height:900px;border:0;z-index:99;background:#fff";
    marco.src = location.pathname + "#estado";
    document.body.append(marco);
    try {
      const d = await until(() => marco.contentDocument?.querySelector('[data-portada="riego"]') && marco.contentDocument, "que Estado dibuje Riego en el marco de PC");
      await sleep(200);
      const caja = (id) => d.querySelector(`[data-portada="${id}"]`).getBoundingClientRect();
      const s = caja("salidas"), a = caja("avisos"), g = caja("riego"), medidas = JSON.stringify({s, a, g});
      assert(a.left >= s.right - 1 && Math.abs(a.left - g.left) <= 1 && g.top >= a.bottom - 1, "Equipos no quedó a la izquierda, con Avisos y Riego apilados a la derecha: " + medidas);
      for (const [x, y] of [[s, a], [s, g], [a, g]])
        assert(x.right <= y.left || y.right <= x.left || x.bottom <= y.top || y.bottom <= x.top, "las tarjetas se superponen: " + medidas);
      // Cada tarjeta mide lo suyo, sin estirarse hasta el pie de la columna vecina.
      const av = d.querySelector('[data-portada="avisos"]'), csAv = getComputedStyle(av), ult = av.lastElementChild;
      const hueco = a.bottom - ult.getBoundingClientRect().bottom - parseFloat(csAv.paddingBottom) - parseFloat(csAv.borderBottomWidth) - parseFloat(getComputedStyle(ult).marginBottom);
      assert(hueco <= 1, "Avisos quedó estirado: le sobran " + hueco + " px abajo");
      // Salidas puede ser más alta que la pila (leyenda de AUTO); lo que no puede es tener hueco abajo.
      const sal = d.querySelector('[data-portada="salidas"]'), csSal = getComputedStyle(sal), ultSal = sal.lastElementChild;
      const huecoSal = s.bottom - ultSal.getBoundingClientRect().bottom - parseFloat(csSal.paddingBottom) - parseFloat(csSal.borderBottomWidth) - parseFloat(getComputedStyle(ultSal).marginBottom);
      assert(huecoSal <= 1, "Salidas quedó estirada: le sobran " + huecoSal + " px abajo");
      // Los huecos entre tarjetas y la adaptación al ancho se verifican en 160-estado-columnas.js.
      // Más mediciones en PC: los puntos en columnas, no una lista a lo ancho con el valor lejos del nombre.
      const medidas2 = d.querySelector('[data-portada="sensores"]');
      if (medidas2?.querySelector(".grupos-sensores")) {
        medidas2.open = true; await sleep(100);
        const columnas = getComputedStyle(medidas2.querySelector(".grupos-sensores")).gridTemplateColumns.split(" ").length;
        assert(columnas >= 2, "Más mediciones en PC tiene " + columnas + " columna(s)");
      }
    } finally { marco.remove(); }
  });

  await test("estado: el triángulo late una sola vez cuando aparece un problema con la pantalla abierta; al entrar y en cada refresco, no", async () => {
    const key = "clima1/clima/temp", alerts = {active: [], history: []};
    const marca = () => $(".marca-problema", tarjeta("Más mediciones"));
    await conEstado((fx) => { fx.sensors = [{key: "clima1/clima/temp", value: 24, age_s: 2}]; }, async (fx) => {
      await until(() => marca()?.hidden, "Más mediciones sin problema");
      fx.sensors = [{key, value: null, age_s: 999}];
      alerts.active = [alertaSensorVencido(key)];
      const primera = await until(() => marca() && !marca().hidden && marca(), "el triángulo del sensor vencido", 8000);
      assert(primera.classList.contains("latido"), "no latió al aparecer");
      await until(() => marca() !== primera, "el refresco siguiente", 8000);
      assert(!marca().hidden && !marca().classList.contains("latido"), "volvió a latir en el refresco");
    }, "estado", {alerts});
    await conEstado((fx) => { fx.sensors = [{key: "clima1/clima/temp", value: null, age_s: 999}]; }, async () => {
      const m = await until(() => marca() && !marca().hidden && marca(), "el triángulo al entrar");
      assert(!m.classList.contains("latido"), "latió al entrar a la pantalla");
    }, "estado", {alerts});
  });

  await test("estado: cada sensor lleva su unidad (°C, %, kPa, ppm, lx)", async () => {
    await conEstado((fx) => {
      fx.sensors = [{key: "clima1/clima/temp", value: 24.3, age_s: 2}, {key: "clima1/clima/rh", value: 55.2, age_s: 2},
        {key: "clima1/clima/vpd", value: 1.234, age_s: 2}, {key: "clima1/clima/co2", value: 812.4, age_s: 2},
        {key: "clima1/clima/lux", value: 12034.7, age_s: 2}, {key: "riego/flujo", value: 0, age_s: 2}];
    }, async () => {
      const txt = sensoresAbiertos().innerText;
      for (const esperado of ["24,3\u00a0°C", "55,2\u00a0%", "1,23\u00a0kPa", "812\u00a0ppm", "12035\u00a0lx"])
        assert(txt.includes(esperado), "falta " + esperado + " en: " + txt);
      assert(!/clima1\/clima\/temp/.test(txt), "sigue mostrando la clave cruda: " + txt);
      assert(fila(sensoresAbiertos(), "Flujo"), "el sensor sin unidad conocida desapareció");
    });
  });

  await test("estado: el controlador dice su variable, unidades y un estado en castellano", async () => {
    await conEstado((fx) => {
      fx.controllers = [
        // Lecturas equivalentes en semianchos: HR en banda; T y VPD en aviso.
        {id: "hr", variable: "rh", active: true, why: "in_band", no_data: false, value: 58.2, target: 60},
        {id: "temp", variable: "temp", active: true, why: "demand", no_data: false, value: 25.2, target: 24},
        {id: "vpd", variable: "vpd", active: true, why: "demand", no_data: false, value: 0.95, target: 1.1},
        {id: "co2", variable: "co2", active: false, why: "no_data", no_data: true}];
    }, async () => {
      const c = $(".metrics"), txt = c.innerText;
      assert(!tarjeta("Control"), "Control tiene que estar integrado en las métricas");
      assert(!/in_band|demand|no_data|co2_/.test(txt), "quedó un estado en inglés: " + txt);
      const m = (v) => $(".metric." + v);
      assert(/58,2\u00a0%/.test(m("rh").innerText) && /60\u00a0%/.test(m("rh").innerText) && /En objetivo/.test(m("rh").innerText), "Humedad: " + m("rh").innerText);
      assert(/25,2\u00a0°C/.test(m("temp").innerText) && /24\u00a0°C/.test(m("temp").innerText) && m("temp").dataset.estado === "warn", "Temperatura: " + m("temp").innerText);
      assert(/0,95\u00a0kPa/.test(m("vpd").innerText) && /1,1\u00a0kPa/.test(m("vpd").innerText) && m("vpd").dataset.estado === "warn", "VPD: " + m("vpd").innerText);
      assert(/Sin lectura/.test(m("co2").innerText), "CO₂: " + m("co2").innerText);
    }, "estado", {controllers: {controllers: [{id: "hr", variable: "rh", band: 5}, {id: "temp", variable: "temp", band: 1}, {id: "vpd", variable: "vpd", band: 0.15}, {id: "co2", variable: "co2", band: 100}]}});
  });

  await test("estado: la causa de una salida se arma en castellano y en Estado no se muestra", async () => {
    await conEstado((fx) => {
      fx.controllers = [{id: "hr", variable: "rh", active: true, why: "in_band", no_data: false, value: 55, target: 60},
        {id: "temp", variable: "temp", active: true, why: "demand", no_data: false, value: 26, target: 24}];
      const o = fx.outputs.find((x) => x.key === "potencia/deshumidificador");
      o.owner = "controlador"; o.cause = "controlador:hr (in_band)";
      const a = fx.outputs.find((x) => x.key === "potencia/aire");
      a.owner = "controlador"; a.cause = "reafirma controlador:temp (demand)"; a.manual = false;
      const b = fx.outputs.find((x) => x.key === "riego/bomba");
      b.owner = "manual"; b.cause = "manual"; b.since_s = 30;
    }, async (fx) => {
      assert(!/manual · manual/.test(salida("riego/bomba").innerText), "repite manual · manual: " + salida("riego/bomba").innerText);
      const txt = $("#app").innerText;
      assert(!/in_band|demand|controlador:/.test(txt), "quedó una clave interna: " + txt);
      assert(!$("#app .causa") && !/ · pide| · en banda| · en objetivo/.test(txt), "Estado muestra la causa: " + txt);
      const causa = (k) => quienManda(fx.outputs.find((o) => o.key === k), fx.controllers, []);
      assert(causa("potencia/deshumidificador") === "Ambiente de humedad · en objetivo", "deshumidificador: " + causa("potencia/deshumidificador"));
      assert(causa("potencia/aire") === "Reafirma ambiente de temperatura · pide", "aire: " + causa("potencia/aire"));
    });
  });

  await test("estado: error conserva datos y marca última lectura; recupera", async () => {
    const f0 = window.fetch, ms0 = STATE_MS;
    try {
      STATE_MS = 80;
      await conEstado((fx) => {
        fx.sensors = [{key: "clima/temp", value: 24, age_s: 2}];
        fx.outputs = [{key: "potencia/deshumidificador", on: false, observed: false, owner: "auto", manual: false, manual_remaining_s: null}];
      }, async () => {
        const frozenFetch = window.fetch;
        const sensor = sensoresAbiertos().innerText;
        window.fetch = (u, o) => String(u).endsWith("/cp/api/state") ? Promise.resolve(new Response('{"error":"sin red de prueba"}', {status: 503})) : frozenFetch(u, o);
        await until(() => /Falló la actualización · sin red de prueba · dato de hace/.test($("#conexion").textContent), "marca error HTTP y edad del último dato");
        assert(sensoresAbiertos().innerText === sensor, "perdió los datos");
        assert(salida("potencia/deshumidificador"), "quitó acciones previas al error HTTP");
        window.fetch = (u, o) => String(u).endsWith("/cp/api/state") ? Promise.reject(new TypeError("falló el transporte")) : frozenFetch(u, o);
        // El corte de red se dice con palabras propias, nunca con el texto técnico del navegador.
        await until(() => /Sin conexión con el master.* · dato de hace/.test($("#conexion").textContent) && !/falló el transporte/.test($("#conexion").textContent), "distingue el error de transporte");
        window.fetch = frozenFetch;
        await until(() => /Actualizado/.test($("#conexion").textContent), "recuperación");
      });
    } finally { window.fetch = f0; STATE_MS = ms0; await abrir("estado"); }
  });

  await test("estado: transporte tardío no invalida el state más nuevo", async () => {
    const f0 = window.fetch, ms0 = STATE_MS;
    try {
      STATE_MS = 10000;
      await abrir("estado");
      const fx = await get("state"), pending = [];
      window.fetch = (u, o) => String(u).endsWith("/cp/api/state")
        ? new Promise((resolve, reject) => pending.push({resolve, reject})) : f0(u, o);
      go();
      await until(() => pending.length === 1, "primer state pendiente");
      go();
      await until(() => pending.length === 2, "segundo state pendiente");
      pending[1].resolve(new Response(JSON.stringify(fx), {status: 200}));
      await until(() => /Actualizado/.test($("#conexion")?.textContent || ""), "state nuevo aceptado");
      pending[0].reject(new TypeError("respuesta anterior falló"));
      await sleep(1100);
      pintarFrescura();
      assert(!$("#frescura").textContent.includes("Sin conexión"), "el error de transporte viejo contaminó la frescura nueva");
    } finally { window.fetch = f0; STATE_MS = ms0; await abrir("estado"); }
  });

  await test("estado: un state viejo no reemplaza la hora del más nuevo", async () => {
    const f0 = window.fetch, ms0 = STATE_MS;
    try {
      STATE_MS = 10000;
      await abrir("estado");
      const current = await get("state");
      current.time = {...current.time, valid: true, local: "2026-10-10 21:10:00", est: false};
      const stale = JSON.parse(JSON.stringify(current));
      stale.time.local = "2001-01-01 03:04:05";
      const pending = [];
      window.fetch = (u, o) => String(u).endsWith("/cp/api/state")
        ? new Promise((resolve) => pending.push(resolve)) : f0(u, o);
      go();
      await until(() => pending.length === 1, "primer state pendiente");
      go();
      await until(() => pending.length === 2, "segundo state pendiente");
      pending[1](new Response(JSON.stringify(current), {status: 200}));
      await until(() => $("#hora").textContent === "21:10", "hora nueva aceptada");
      pending[0](new Response(JSON.stringify(stale), {status: 200}));
      await sleep(100);
      pintarReloj();
      assert($("#hora").textContent === "21:10", "la hora de state viejo reemplazó el ancla reciente");
    } finally { window.fetch = f0; STATE_MS = ms0; await abrir("estado"); }
  });

  await test("estado: refresca sensores con input enfocado y conserva borrador", async () => {
    const ms0 = STATE_MS;
    STATE_MS = 80;
    try {
      await conEstado((fx) => {
        fx.sensors = [{key: "clima/temp", value: 24, age_s: 2}];
        fx.outputs = [{key: "potencia/deshumidificador", on: false, observed: false, owner: "auto", manual: false, manual_remaining_s: null}];
      }, async (fx) => {
        const input = await until(() => $('[data-draft="nota"]'), "el campo de nota en Estado");
        input.closest("details").open = true;  // Notas arranca plegada: un campo oculto no toma el foco
        const tarjetaSensores = sensoresAbiertos();
        const valor = [...tarjetaSensores.querySelectorAll(".medicion-valor b")].find((el) => el.textContent === "24\u00a0°C");
        assert(valor, "falta la lectura inicial");
        input.value = "17"; input.dispatchEvent(new Event("input")); input.focus(); input.setSelectionRange(1, 1);
        fx.sensors.find((s) => s.key.endsWith("/temp")).value = 42;
        await until(() => sensoresAbiertos().innerText.includes("42\u00a0°C"), "dato con foco");
        assert(tarjetaSensores.isConnected && valor.isConnected && valor.textContent === "42\u00a0°C", "reemplazó sensores durante la edición");
        assert(document.activeElement === input && input.value === "17" && input.selectionStart === 1, "perdió foco, borrador o cursor");
      });
    } finally { delete drafts.nota; STATE_MS = ms0; await abrir("estado"); }
  });

  await test("tareas guardadas: al volver a Estado no queda abierto el editor de la visita anterior ni su borrador viejo", async () => {
    const fx = JSON.parse(JSON.stringify(await get("state")));
    const output = fx.outputs.find((o) => o.key === "potencia/aire") || fx.outputs.find((o) => !o.climate);
    assert(output, "el fixture no publica una salida binaria para la tarea");
    const f0 = window.fetch, tasks = [{id: "t1", name: "Ventilar", path: "manual", body: {output: output.key, on: true, minutes: 10}}];
    window.fetch = (u, o = {}) => {
      const url = String(u);
      if (url.endsWith("/cp/api/state")) return Promise.resolve(new Response(JSON.stringify(fx)));
      if (url.endsWith("/cp/api/tasks") && !o.method) return Promise.resolve(new Response(JSON.stringify({tasks})));
      return f0(u, o);
    };
    const editar = () => clic($$("button", $('[data-task-id="t1"]')).find((b) => b.textContent === "Editar"));
    try {
      await abrir("control/tareas");
      await until(() => $('[data-task-id="t1"]'), "la fila de la tarea guardada");
      await editar();
      await until(() => $(".tareas-editor") && visible($(".tareas-editor")), "el editor de la tarea abierto");
      await abrir("atajos");
      tasks[0].name = "Ventilar tarde";  // otra pestaña cambió la tarea mientras esta pantalla estaba en otra sección
      await abrir("control/tareas");
      await until(() => $('[data-task-id="t1"]')?.textContent.includes("Ventilar tarde"), "la lista actual del master");
      assert(!($(".tareas-editor") && visible($(".tareas-editor"))), "al volver a Estado quedó abierto el editor de la visita anterior");
      await editar();
      const nombre = await until(() => $('[data-draft="tarea:t1:nombre"]'), "el nombre de la tarea al editarla de nuevo");
      assert(nombre.value === "Ventilar tarde", "el editor muestra el borrador viejo: " + nombre.value);
    } finally { window.fetch = f0; await abrir("estado"); }
  });

  const tamano = (el) => parseFloat(getComputedStyle(el).fontSize);
  // Verdadero si todo el texto de el cae en una misma línea (sus fragmentos tienen un solo borde superior, con 8 px de tolerancia).
  const unaLineaDeTexto = (doc, el) => {
    const r = doc.createRange(); r.selectNodeContents(el);
    const tops = [...r.getClientRects()].filter((q) => q.width > 0 && q.height > 0).map((q) => q.top);
    return tops.length > 0 && Math.max(...tops) - Math.min(...tops) < 8;
  };

  await test("estado: T, HR y VPD grandes y su número a la vista sin scroll en 375×812, con la fase arriba", async () => {
    const marco = document.createElement("iframe");
    marco.style.cssText = "position:fixed;left:0;top:0;width:375px;height:812px;border:0;z-index:99;background:#fff";
    marco.src = location.pathname + "#estado";
    document.body.append(marco);
    try {
      await until(() => marco.contentDocument && marco.contentDocument.querySelector(".metrics .metric"), "que Estado dibuje en el marco");
      await sleep(200);
      const d = marco.contentDocument, w = marco.contentWindow;
      assert(w.innerWidth === 375 && w.innerHeight === 812, "el marco no mide 375×812: " + w.innerWidth + "×" + w.innerHeight);
      const metricas = [...d.querySelectorAll(".metrics .metric")];
      assert(metricas.length === (d.querySelector(".metric.co2") ? 4 : 3) && !d.querySelector(".metric.light"), "métricas: " + metricas.length);
      for (const m of metricas) {
        const r = m.querySelector(".big").getBoundingClientRect();
        assert(r.bottom <= 812, "el número de '" + m.innerText.split("\n")[0] + "' queda fuera de la primera pantalla (baja hasta " + Math.round(r.bottom) + " px)");
        assert(tamano(m.querySelector(".big")) >= 26, "el número de '" + m.innerText.split("\n")[0] + "' es chico");
      }
      const fase = d.querySelector(".phase-line");
      assert(fase.getBoundingClientRect().bottom <= 812, "la fase queda fuera de la primera pantalla");
      // El alto de la caja ya no sirve de medida: la tarjeta trae más piezas. Se mira si el nombre de la fase cae en una sola línea de texto.
      assert(unaLineaDeTexto(d, fase.querySelector("b")), "el nombre de la fase ocupa más de una línea: " + fase.querySelector("b").getBoundingClientRect().height);
      // De día o de noche: los pies más largos realistas entran en una línea (de noche bajaba el VPD 17 px).
      for (const texto of ["Objetivo noche 1,15\u00a0kPa", "Objetivo noche 21,5\u00a0°C", "Ambiente propio 60,5\u00a0%"]) {
        const pie = d.createElement("div");
        pie.className = "mute metric-foot";
        pie.textContent = texto;
        d.querySelector(".metric.vpd .pie-metrica").append(pie);
        const alto = pie.getBoundingClientRect().height;
        pie.remove();
        assert(alto < 20, "'" + texto + "' ocupa dos líneas en 375 px (" + alto + " px)");
      }
    } finally { marco.remove(); }
  });

  await test("estado: sin lecturas muestra el chip sin rayas y un nombre de fase largo entra en dos líneas", async () => {
    await conEstado((fx) => {
      fx.controllers = [];
      fx.sensors = fx.sensors.filter((x) => !/\/(temp|rh|vpd|co2)$/.test(x.key));
      fx.sensors.push({key: "clima/temp", value: "n/a", age_s: 3});
      fx.light.state = "unknown";
      fx.phase = "floración tardía de las plantas madre";
    }, async () => {
      const m = $$(".metrics .metric");
      assert(m.length === 3, "hay " + m.length + " métricas");
      for (const x of m) assert(!$(".big .valor", x) && /Sin lectura/.test($(".estado-metrica", x).textContent), x.innerText);
      assert(!/NaN|Sin dato|undefined|null/.test($(".metrics").innerText), "texto roto: " + $(".metrics").innerText);
      const fase = $(".phase-line");
      const nombre = fase.querySelector("b"), alto = nombre.getBoundingClientRect().height;
      assert(alto <= 2 * parseFloat(getComputedStyle(fase).lineHeight) + 1 && nombre.scrollWidth <= fase.clientWidth + 1, "un nombre de fase largo pasa de dos líneas o se corta: " + alto);
    });
  });

  await test("estado: 'Actualizado' va en 24 h", async () => {
    assert(horaLocal(new Date(2026, 0, 1, 15, 17, 47)) === "15:17:47" && horaLocal(new Date(2026, 0, 1, 0, 5, 7)) === "00:05:07", "horaLocal no da 24\u00a0h");
    const segundos = (h) => h.split(":").reduce((n, s) => n * 60 + Number(s), 0);
    const antes = segundos(horaDelMaster((await get("state")).time));
    await abrir("estado");
    const m = /Actualizado ((?:[01]\d|2[0-3]):[0-5]\d:[0-5]\d)/.exec($("#conexion").textContent);
    const despues = segundos(horaDelMaster((await get("state")).time));
    const desde = (s) => (s - antes + 86400) % 86400;
    assert(m && desde(segundos(m[1])) <= desde(despues), "dice '" + $("#conexion").textContent + "' fuera del intervalo del reloj del master");
  });

  await test("CO₂ estado: con luces apagadas conserva la lectura en blanco y muestra el objetivo de día", async () => {
    await conHistoria(completa, async () => {
      const m = $(".metric.co2");
      assert($(".big .valor", m).textContent === "850\u00a0ppm", "la barrera de luz borró la lectura");
      assert(/Objetivo de día 1000\u00a0ppm/.test(m.textContent) && !/450\u00a0ppm/.test(m.textContent), "tomó el objetivo de noche: " + m.textContent);
      // El freno sale como chip «Pausado» en la fila de estado, con el motivo en el title; el pie ya no lo repite.
      const chip = $("[data-pausado]", m);
      assert(chip && chip.textContent.includes("Pausado") && chip.title === "No se inyecta: las luces no están prendidas", "no explica el freno: " + m.innerText);
      // Bajo el objetivo de día con las luces apagadas es lo esperado: la cifra es neutra y no hay chip de desvío.
      assert(m.dataset.estado === "neutral" && !$(".estado-metrica:not([hidden])", m), "de noche lo marca como problema: " + m.dataset.estado + " · " + ($(".estado-metrica", m)?.textContent || ""));
      // Con el freno a la vista el número va en el color apagado, no en el neutro.
      const probe = document.createElement("span"); probe.style.color = "var(--muted)"; m.append(probe);
      const apagado = getComputedStyle(probe).color; probe.remove();
      assert(getComputedStyle($(".valor", m)).color === apagado, "el CO₂ pausado no usa el color apagado: " + getComputedStyle($(".valor", m)).color + " ≠ " + apagado);
    }, "estado", {...apiCo2, state: (st) => ({...apiCo2.state(st), light: {...st.light, state: "off"}, controllers: [co2Vivo({value: undefined, target: undefined, active: false, why: "co2_lights_off"})]})});
  });

  await test("estado: los atajos llevan a Gráficos", async () => {
    await abrir("estado");
    assert($$("#atajos a").some((a) => a.textContent === "Gráficos" && a.getAttribute("href") === "#graficos"), "falta el acceso a Gráficos");
  });

  await test("API incierta: refresca estado después del único POST y no reenvía la orden", async () => {
    await conEstado((fx) => { fx.outputs.push({key: "riego/zona1", on: false, observed: false, owner: "auto", manual: false, manual_remaining_s: null}); }, async () => {
      const f0 = window.fetch, secuencia = [];
      let pedidos = 0, consultas = 0;
      window.fetch = (u, o) => {
        const path = String(u).split("/cp/api/")[1] || "";
        if (o?.method === "POST" && path === "manual") {
          pedidos++;
          secuencia.push("post");
          return Promise.resolve(new Response('{"ok":false,"error":"resultado incierto: consultá el estado antes de repetirlo"}', {status: 503}));
        }
        if (o?.method !== "POST" && path === "state") {
          consultas++;
          secuencia.push("state");
        }
        return f0(u, o);
      };
      try {
        await order("riego/zona1", "manual", {output: "riego/zona1", on: true, minutes: 30}, () => api("auto", {output: "riego/zona1"}), () => api("state"));
        assert(pedidos === 1, "la orden se reintentó automáticamente: " + pedidos);
        assert(secuencia.indexOf("state") > secuencia.indexOf("post") && consultas > 0, "no consultó estado después del 503: " + secuencia);
        assert($$(".toast").some((t) => t.textContent.includes("resultado incierto")), "no dejó visible la incertidumbre");
      } finally { window.fetch = f0; $$(".toast").forEach((t) => t.remove()); }
    });
  });

  // ---- Detalles: salidas en una línea, nombres humanos, sensores por punto ----
  await test("detalles estado: cada salida ocupa una línea con nombre humano, y tocarla abre la descripción", async () => {
    salidasAbiertas.clear();
    await abrir("estado");
    const grupo = $("details.salidas-normales");
    if (grupo && !grupo.open) grupo.open = true;
    const filas = $$("#app details.salida");
    assert(filas.length >= 3, "no hay salidas plegables");
    for (const d of filas) {
      assert(!d.open, d.dataset.key + " arranca abierta");
      const r = $("summary", d).getBoundingClientRect();
      assert(r.height < 70 && r.right <= innerWidth, d.dataset.key + " ocupa " + Math.round(r.height) + " px de alto en el resumen");
      assert(!/\//.test($(".nombre", d).textContent), "el nombre lleva la clave: " + $(".nombre", d).textContent);
    }
    const deshumidificador = filas.find((d) => d.dataset.key === "potencia/deshumidificador");
    assert($(".nombre", deshumidificador).textContent === "Deshumidificador", "nombre: " + $(".nombre", deshumidificador).textContent);
    assert(!visible($("a.salida-equipo", deshumidificador)), "la descripción se ve con la fila cerrada");
    await clic($("summary", deshumidificador));
    assert(deshumidificador.open && !$(".causa", deshumidificador) && visible($("a.salida-equipo", deshumidificador)) && $$(".selector-salida button", deshumidificador).length === 3, "la fila no abre su descripción o le falta ON/AUTO/OFF");
    await abrir("estado");
    assert($$("#app details.salida").find((d) => d.dataset.key === "potencia/deshumidificador").open, "se cerró al refrescar");
    await clic($("summary", $$("#app details.salida").find((d) => d.dataset.key === "potencia/deshumidificador")));
    await abrir("estado");
    const grupoCerrado = $("details.salidas-normales");
    if (grupoCerrado && !grupoCerrado.open) grupoCerrado.open = true;
    assert(!$$("#app details.salida").find((d) => d.dataset.key === "potencia/deshumidificador").open, "no se pudo volver a cerrar");
    if (grupoCerrado?.open) grupoCerrado.open = false;
  });

  await test("detalles estado: dos salidas con el mismo nombre se distinguen por su equipo", async () => {
    await conEstado((fx) => { fx.outputs.push({...fx.outputs[0], key: "riego2/zona1"}, {...fx.outputs[0], key: "riego3/zona1"}); }, async () => {
      const nombres = $$("#app details.salida .nombre").map((n) => n.textContent);
      assert(nombres.includes("Zona 1 (riego2)") && nombres.includes("Zona 1 (riego3)"), "nombres: " + nombres.join(" | "));
      assert(new Set(nombres).size === nombres.length, "quedaron nombres repetidos: " + nombres.join(" | "));
    });
  });

  await test("detalles estado: los sensores van agrupados por punto, con la variable por nombre", async () => {
    await conEstado((fx) => {
      fx.sensors = [{key: "clima1/clima/temp", value: 24.3, age_s: 2}, {key: "clima1/clima/rh", value: 55.2, age_s: 2},
        {key: "bajomesa/temp", value: 21, age_s: 2}];
    }, async () => {
      const grupos = $$(".grupo", sensoresAbiertos());
      assert(grupos.length === 2, grupos.length + " grupos");
      assert($("h3", grupos[0]).textContent === "Clima 1" && /Temperatura[\s\S]*Humedad/.test(grupos[0].innerText), "grupo 1: " + grupos[0].innerText);
      assert($("h3", grupos[1]).textContent === "Bajomesa" && /Temperatura\s*21\u00a0°C/.test(grupos[1].innerText), "grupo 2: " + grupos[1].innerText);
    });
  });

  await test("estado: los puntos de dos equipos con el mismo punto quedan como Clima 1 y Clima 2", async () => {
    await conEstado((fx) => {
      fx.sensors = [{key: "clima1/clima/temp", value: 24, age_s: 2}, {key: "clima2/clima/temp", value: 25, age_s: 2},
        {key: "riego1/suelo/rh", value: 40, age_s: 2}, {key: "riego2/suelo/rh", value: 45, age_s: 2}];
    }, async () => {
      const nombres = $$(".grupo h3", sensoresAbiertos()).map((x) => x.textContent);
      assert(nombres.join("|") === "Clima 1|Clima 2|Suelo (Riego 1)|Suelo (Riego 2)", "grupos: " + nombres.join("|"));
      assert(!/\//.test(sensoresAbiertos().innerText), "quedó una clave con barra: " + sensoresAbiertos().innerText);
    });
  });

  await test("estado: las salidas distinguen automático de pedido manual, con cualquier nombre", async () => {
    const salidas = [["potencia/deshumidificador", true], ["potencia/aire", false], ["potencia/co2", true], ["riego/bomba", true], ["riego/zona1", false],
      ["potencia/luz", false], ["potencia/algo_raro", false], ["potencia/co2_valvula", true]];
    for (const manual of [false, true]) await conEstado((fx) => {
      const base = fx.outputs[0];
      fx.outputs = salidas.map(([key, on]) => ({...base, key, on, manual, observed: on, manual_cmd: null, reported: null, command: null, effective_command: null}));
    }, async () => {
      for (const [key, on] of salidas) {
        // Una manual confirmada dice su estado sin abrir la fila; la mano marca que es manual.
        // La pastilla dice Prendido/Apagado; quién manda va en la fila: «a mano» con el ícono de mano, o no.
        const fila = salida(key), etiqueta = $("summary [data-salida-estado]", fila), sub = $("summary .salida-sub", fila)?.textContent ?? "";
        const conMano = $("summary .salida-aviso", fila)?.getAttribute("aria-label") === "Manual";
        assert(etiqueta && (on ? /^Prendid[oa]$/ : /^Apagad[oa]$/).test(etiqueta.textContent), key + " dice " + etiqueta?.textContent + " y tendría que decir " + (on ? "Prendido" : "Apagado"));
        assert(conMano === manual && /a mano/.test(sub) === manual, key + " con manual=" + manual + " dice «" + sub + "»");
      }
    });
  });

  await test("estado: apagada es gris neutro; el naranja queda para sin señal y avisos", async () => {
    await conEstado((fx) => {
      fx.outputs = fx.outputs.map((o, i) => ({...o, manual: false, manual_cmd: null, on: i !== 0, observed: i !== 0, reported: {on: i !== 0, on_age_s: 1}, command: {on: i !== 0}, effective_command: {on: i !== 0}}));
      fx.devices.silent = ["riego1"];
    }, async (fx) => {
      const color = (e) => getComputedStyle(e).color;
      const pildoras = $$("#app details.salida summary [data-salida-estado]");
      const apagada = pildoras.find((x) => /(OFF|Apagad[oa])$/.test(x.textContent)), prendida = pildoras.find((x) => /(ON|Prendid[oa])$/.test(x.textContent));
      assert(apagada && prendida, "faltan pastillas ON/OFF: " + pildoras.map((x) => x.textContent).join(" | "));
      const mute = getComputedStyle($(".mute")).color;
      // Regla G: una sola franja de «Sin señal» arriba de Estado, no una por sensor.
      const franjas = $$("#app .notice.error").filter((p) => /Sin señal/.test(p.textContent));
      assert(franjas.length === 1, "tiene que haber una sola franja de «Sin señal», hay " + franjas.length);
      const sinSenal = franjas[0];
      assert(color(apagada) === mute, "apagada no es gris: " + color(apagada) + " contra " + mute);
      assert(color(apagada) !== color(sinSenal) && !apagada.classList.contains("warn"), "apagada sigue en color de aviso");
      assert(color(prendida) !== color(apagada), "prendida y apagada se ven igual");
    });
  });

  await test("estado: todos los decimales de lectura llevan coma", async () => {
    await conEstado((fx) => {
      fx.sensors = [{key: "clima/temp", value: 24.34, age_s: 2}, {key: "clima/rh", value: 55.2, age_s: 2}, {key: "clima/vpd", value: 1.339, age_s: 2}];
      fx.controllers = [{id: "vpd", variable: "vpd", active: true, why: "demand", no_data: false, value: 1.339, target: 1.1}];
    }, async () => {
      const txt = $("#app").innerText;
      const sueltos = txt.match(/\d\.\d+ ?(kPa|%|°C|ppm)/g);
      assert(!sueltos, "quedaron decimales con punto: " + sueltos);
      assert(/1,34\u00a0kPa/.test(sensoresAbiertos().innerText) && /24,3\u00a0°C/.test(txt), "no muestra 1,34\u00a0kPa y 24,3\u00a0°C: " + txt);
    });
  });

  await test("estado: problemas a la vista y detalle plegado", async () => {
    // Orden de fábrica: Aire no es tarjeta de portada (es una fila de Equipos); Mediciones va primero y En objetivo hoy, después de Fase.
    assert(IDS_PORTADA.join() === "mediciones,fase,objetivo,salidas,atajos,avisos,riego,sensores,notas,pendientes",
      "la portada de fábrica no sigue Mediciones, Fase, En objetivo hoy, Equipos, Atajos, Avisos, Riego, Más mediciones, Notas y Pendiente: " + IDS_PORTADA.join(","));
    assert(normalizarPortada({orden: "pendientes,fase,mediciones,atajos,salidas,avisos,riego,tareas,sensores,notas".split(",")}).orden.join() === IDS_PORTADA.join(), "no migra el orden de fábrica anterior");
    const claves = Object.keys(localStorage).filter((k) => k.startsWith("cp-preferencias"));
    const antes = claves.map((k) => [k, localStorage.getItem(k)]);
    claves.forEach((k) => localStorage.removeItem(k));
    // El marco también lee las preferencias del master: otro test pudo dejar ahí una elección de salidas.
    const vistasAntes = await get("views");
    if (vistasAntes.pantalla) { const {salidas, ...resto} = vistasAntes.pantalla; await post("views", {pantalla: resto}); }
    const sinStorageAntes = [...preferenciasSinStorage]; preferenciasSinStorage.clear();
    const marco = document.createElement("iframe");
    marco.style.cssText = "position:fixed;left:0;top:0;width:390px;height:844px;border:0;z-index:99;background:#fff";
    marco.src = location.pathname + "#estado";
    document.body.append(marco);
    try {
      salidasAbiertas.clear();
      salidasNormalesAbiertas = false;
      await until(() => marco.contentDocument?.querySelector(".metrics"), "Estado en un marco limpio", 8000);
      const limpio = marco.contentDocument;
      await sleep(200);
      assert(marco.contentWindow.eval("medicionesAbiertas") === false, "Más mediciones arranca abierta");
      const masLimpio = limpio.querySelector('[data-portada="sensores"]');
      assert(masLimpio && masLimpio.tagName === "DETAILS" && !masLimpio.open, "Más mediciones no entra plegada");
      const devices = {devices: [
        {id: "potencia", label: "Potencia", links: ["extractor", "luz", "aire", "deshumidificador", "calefactor"].map((role) => ({key: "potencia/" + role, role, entity: "switch/" + role, label: role[0].toUpperCase() + role.slice(1)}))},
        {id: "mudo", label: "Clima mudo", links: [{key: "potencia/ventilador", role: "ventilador", entity: "switch/ventilador", label: "Ventilador"}]}
      ]};
      await conEstado((fx) => {
        const base = fx.outputs[0] || {};
        // De la salida real se copian sólo los campos que no se fijan acá: una orden en vuelo del master del arnés
        // (command_pending) pondría todas «en gracia», sin problema, y caerían en «Más salidas».
        const sana = (key, extra = {}) => ({...base, key, on: true, observed: true, manual: false, owner: "controlador", cause: "", since_s: 1,
          command_pending: false, starts_in_s: null,
          manual_remaining_s: null, manual_cmd: null, climate: false, command: {on: true}, effective_command: {on: true}, reported: {on: true, on_age_s: 1}, ...extra});
        fx.outputs = [
          sana("potencia/extractor"),
          sana("potencia/luz", {observed: false, reported: {on: false, on_age_s: 3}}),
          sana("potencia/aire", {on: false, observed: null, command: null, effective_command: null, reported: null}),
          sana("potencia/deshumidificador", {manual: true, manual_remaining_s: 600, owner: "manual", cause: "manual", manual_cmd: {on: true}}),
          sana("potencia/ventilador"),
          sana("potencia/calefactor", {climate: true, command: {on: true, mode: "cool"}, effective_command: {on: true, mode: "cool"}, reported: {on: true, mode: "heat", on_age_s: 2, mode_age_s: 2}})
        ];
        fx.devices.silent = ["mudo"];
        fx.irrigation.running = false;
        fx.sensors = [{key: "clima/temp", value: 24.2, age_s: 2}, {key: "clima/rh", value: 55, age_s: 2}, {key: "clima/vpd", value: 1.2, age_s: 2}, {key: "extra/suelo/temp", value: null, age_s: 400}];
      }, async (fx) => {
        const antesDe = (a, b) => !!(a.compareDocumentPosition(b) & Node.DOCUMENT_POSITION_FOLLOWING);
        assert($(".metrics") && $(".phase-line") && $(".atajos") && antesDe($(".metrics"), $(".phase-line")) && antesDe($(".phase-line"), $(".atajos")), "mediciones, fase y actividad no quedaron en ese orden de fábrica");
        assert(!$('[data-portada="riego"]'), "hay tarjeta de riego sin riego");
        const mas = tarjeta("Más mediciones");
        assert(mas && mas.tagName === "DETAILS");
        mas.open = false;
        assert(/vencido/i.test($("summary", mas).textContent) && visible($("summary .marca-problema", mas)) && !$("summary .marca-problema", mas).hidden, "el sensor vencido no se lee con Más mediciones cerrado: " + $("summary", mas).textContent);
        const grupo = $("details.salidas-normales");
        assert(grupo && !grupo.open && /^Ver 1 más$/.test($("summary", grupo).textContent), "las salidas normales no arrancan plegadas: " + (grupo ? $("summary", grupo).textContent : "sin plegado")
          + "; problemas: " + fx.outputs.map((o) => o.key + " " + (evidenciaSalida(o).problema || "ninguno")).join(", "));
        const sana = $$("details.salida", grupo).find((d) => d.dataset.key === "potencia/extractor");
        assert(sana && !sana.open && !visible($("summary", sana)), "la salida sana se ve sin abrir Más salidas");
        const fila = (key) => $$("#app details.salida").find((d) => d.dataset.key === key);
        const fuera = (key) => {
          const d = fila(key);
          assert(d && !grupo.contains(d) && !d.open && visible($("summary", d)), key + " no queda a la vista con su fila cerrada");
          assert($("summary", d).getBoundingClientRect().height < 90, key + " pasa del nombre y dos líneas de detalle: " + $("summary", d).getBoundingClientRect().height);
          return d;
        };
        const luz = fuera("potencia/luz"), aire = fuera("potencia/aire"), manual = fuera("potencia/deshumidificador"), mudo = fuera("potencia/ventilador"), distinta = fuera("potencia/calefactor");
        const pill = (d) => $("summary [data-salida-estado]", d).textContent;
        assert(pill(luz) === "Apagada" && !$("summary [data-salida-estado]", luz).classList.contains("ok") && !$("summary .salida-problema", luz), "la luz repite el desacuerdo o lo pinta de verde: " + $("summary", luz).textContent + " / " + pill(luz));
        const avisoLuz = $('[data-aviso="salida-distinta:potencia/luz"]');
        assert(avisoLuz && /Estado reportado distinto de la orden/.test(avisoLuz.textContent) && $("a", avisoLuz)?.textContent === "Ver el equipo", "el desacuerdo no quedó sólo en Avisos: " + (avisoLuz ? avisoLuz.textContent : "sin aviso"));
        assert(pill(aire) === "Sin confirmar" && /Salida: sin estado reportado/.test($("summary", aire).textContent), "aire: " + $("summary", aire).textContent);
        assert(pill(manual) === "Prendido" && $("summary .salida-aviso[aria-label='Manual']", manual) && !$("summary .salida-problema", manual), "manual: " + $("summary", manual).textContent + " / " + pill(manual));
        assert(pill(mudo) === "Sin confirmar" && /Nodo: sin respuesta/.test($("summary", mudo).textContent), "señal vencida: " + $("summary", mudo).textContent);
        assert(pill(distinta) === "Sin confirmar" && /Configuración distinta/.test($("summary", distinta).textContent), "configuración: " + $("summary", distinta).textContent);
        assert(!/estado reportado (ON|OFF) y la orden es/.test($(".salud")?.innerText || ""), "el banner sigue contando el desacuerdo: " + ($(".salud")?.innerText || ""));
        assert(document.documentElement.scrollWidth <= innerWidth + 1, "desborda a 390 px: " + document.documentElement.scrollWidth);
        assert($("summary", luz).getBoundingClientRect().right <= innerWidth + 1, "la fila con problema se sale de la pantalla");
        const luzFx = fx.outputs.find((o) => o.key === "potencia/luz");
        luzFx.observed = true; luzFx.reported = {on: true, on_age_s: 1};
        await until(() => fila("potencia/luz")?.closest("details.salidas-normales"), "la discrepancia resuelta no volvió al plegado", 8000);
        luzFx.observed = false; luzFx.reported = {on: false, on_age_s: 3};
        await until(() => { const d = fila("potencia/luz"); return d && !d.closest("details.salidas-normales") && $('[data-aviso="salida-distinta:potencia/luz"]'); }, "la discrepancia nueva no salió del plegado", 8000);
        const abierto = $("details.salidas-normales");
        abierto.open = true;
        await until(() => { const g = $("details.salidas-normales"); return g && g !== abierto && g.open; }, "Más salidas no conserva que estaba abierta", 8000);
        $("details.salidas-normales").open = false;
        const prefsKey = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(String(fx.room || "cuarto"));
        localStorage.setItem(prefsKey, JSON.stringify({portada: {visibles: ["salidas", "mediciones", "fase"], orden: ["salidas", "mediciones", "fase"]}}));
        await abrir("estado");
        const ids = $$("#app [data-portada]").map((el) => el.dataset.portada);
        assert(ids[0] === "salidas" && ids.indexOf("fase") > ids.indexOf("mediciones"), "pisa el orden elegido: " + ids.join(","));
        const guardado = JSON.parse(localStorage.getItem(prefsKey) || "{}");
        assert(guardado.portada.orden[0] === "salidas" && guardado.portada.orden[1] === "mediciones" && guardado.portada.orden[2] === "fase", "reescribió la preferencia: " + (guardado.portada.orden || []).join(","));
        localStorage.setItem(prefsKey, JSON.stringify({portada: {visibles: [], orden: [...IDS_PORTADA]}}));
        await abrir("estado");
        assert($$("#app [data-portada]").length === 0, "la portada vacía sigue mostrando tarjetas");
        assert(!/estado reportado (ON|OFF) y la orden es/.test($(".salud")?.innerText || "") && $("#conexion"), "sin tarjetas se esconde la conexión o vuelve el banner: " + ($(".salud")?.innerText || ""));
      }, "estado", {devices, alerts: {active: [alertaSensorVencido("extra/suelo/temp")], history: []}});
    } finally {
      marco.remove();
      if (vistasAntes.pantalla) await post("views", {pantalla: vistasAntes.pantalla});
      sinStorageAntes.forEach(([k, v]) => preferenciasSinStorage.set(k, v));
      Object.keys(localStorage).filter((k) => k.startsWith("cp-preferencias")).forEach((k) => localStorage.removeItem(k));
      antes.forEach(([k, v]) => localStorage.setItem(k, v));
      const g = document.querySelector("details.salidas-normales");
      if (g?.open) g.open = false;
    }
  });

  await test("estado: salud, clima y fase ; después Equipos, Atajos, Avisos, Más mediciones y Notas al final", async () => {
    medicionesAbiertas = false;
    await conEstado((fx) => { fx.storage = {kind: "sd", ok: false, last_error: "SD no disponible"}; fx.irrigation.running = false; }, async () => {
      const antes = (a, b) => !!(a.compareDocumentPosition(b) & Node.DOCUMENT_POSITION_FOLLOWING);
      const mediciones = tarjeta("Más mediciones"), notas = tarjeta("Notas");
      const orden = [$(".salud"), $(".metrics"), $(".phase-line"), $("[data-portada=salidas]"), $(".atajos"), $("[data-portada=avisos]"), mediciones, notas].filter(Boolean);
      assert(orden.every(Boolean), "falta un bloque: " + orden.map(Boolean));
      for (let i = 1; i < orden.length; i++) assert(antes(orden[i - 1], orden[i]), "el bloque " + i + " quedó fuera de orden");
      assert(mediciones.tagName === "DETAILS" && !mediciones.open, "Más mediciones no arranca plegada");
      const nota = $("textarea", notas);
      assert(notas.tagName === "DETAILS" && !notas.open && !visible(nota), "Notas no arranca plegada");
      notas.open = true;
      assert(visible(nota) && visible($("button", notas)), "Notas abierta no muestra el campo y Guardar");
      assert(nota.getAttribute("aria-label") === "Nota" && !$("label", notas), "Notas repite la etiqueta visible o pierde su nombre accesible");
      const tema = document.documentElement.dataset.theme;
      try {
        for (const t of ["light", "dark"]) {
          document.documentElement.dataset.theme = t;
          const titulo = getComputedStyle($("[data-portada=salidas] h2"));
          for (const card of [mediciones]) {
            const resumen = getComputedStyle($(":scope > summary", card));
            for (const propiedad of ["color", "fontSize", "fontWeight", "letterSpacing"]) assert(resumen[propiedad] === titulo[propiedad], card.innerText.split("\n")[0] + ": el resumen no usa el estilo del título en " + t + " (" + propiedad + ")");
          }
        }
      } finally { if (tema === undefined) delete document.documentElement.dataset.theme; else document.documentElement.dataset.theme = tema; }
    });
  });

  await test("estado: lo que el equipo dice distinto de la orden es una alerta arriba y su salida va primero", async () => {
    // Una salida sin dueño y sin orden (command null) no tiene orden con qué discrepar. La salida
    // del simulador puede no tener dueño: se le da una orden para que haya algo distinto de la orden.
    await conEstado((fx) => { const o = fx.outputs[2]; o.observed = !o.on; o.owner ||= "base"; o.command ??= {on: o.on, cause: ""}; fx.outputs.forEach((x, i) => { if (i !== 2) x.observed = x.on; }); }, async (fx) => {
      const aviso = $('[data-aviso^="salida-distinta:"]');
      assert(aviso && /Estado reportado distinto de la orden/.test(aviso.textContent) && !/estado reportado (ON|OFF) y la orden es/.test($(".salud")?.innerText || ""), "la alerta no está en Avisos: " + (aviso ? aviso.textContent : $(".avisos")?.innerText));
      assert($("details.salida").dataset.key === fx.outputs[2].key, "la salida con diferencia tiene que ir primero: " + $("details.salida").dataset.key);
    });
  });

  await test("estado: el relé de alimentación sólo genera una discrepancia cuando tiene una orden", async () => {
    for (const conOrden of [false, true]) {
      await conEstado((fx) => {
        const key = "prueba/lamparas";
        fx.light.power = {key};
        fx.outputs = [{key, on: true, observed: false, command: conOrden ? {on: true} : null}];
      }, () => {
        const aviso = $('[data-aviso="salida-distinta:prueba/lamparas"]');
        assert(!!aviso === conOrden && (!aviso || /Estado reportado distinto de la orden/.test(aviso.textContent)), aviso ? aviso.textContent : "sin aviso");
      });
    }
  });

  await test("estado: «Flujo 0» se lee «Sin flujo»; el historial sólo avisa cuando falla (disco, SD o sin destino)", async () => {
    await conEstado((fx) => { fx.sensors = [...fx.sensors.filter((x) => x.key !== "riego/flujo"), {key: "riego/flujo", value: 0, age_s: 2}]; fx.storage = {kind: "disk", ok: true, last_error: null}; }, async () => {
      const t = sensoresAbiertos(); assert(/Sin flujo/.test(t.innerText) && !/Flujo\s*0\b/.test(t.innerText), "flujo: " + t.innerText);
      assert(!/historial|SD/i.test(($(".salud") || {innerText: ""}).innerText), "PC con disco sano: no hay nada que avisar: " + ($(".salud") || {innerText: ""}).innerText);
    });
    await conEstado((fx) => { fx.storage = {kind: "sd", ok: false, last_error: "SD no disponible"}; }, async () => { assert(/No se pudo guardar el historial en la tarjeta SD del master: SD no disponible/.test($(".salud").innerText), "ESP32 sin SD: " + $(".salud").innerText); });
    await conEstado((fx) => { fx.storage = {kind: "none", ok: false, last_error: null}; }, async () => { assert(/No hay dónde guardar el historial/.test($(".salud").innerText) && !/Sin SD/.test($(".salud").innerText), "PC sin disco: " + $(".salud").innerText); });
    await conEstado((fx) => { fx.storage = {kind: "disk", ok: false, last_error: "disco lleno"}; }, async () => { assert(/disco lleno/.test($(".salud").innerText), "disco con falla: " + $(".salud").innerText); });
    await conEstado((fx) => { fx.storage = {kind: "disk", ok: true, last_error: null, system_card: true}; }, async () => { const t = $(".salud")?.innerText || ""; assert(/microSD donde arranca el sistema/.test(t), "Pi con datos en la microSD: " + t); });
    await conEstado((fx) => { fx.storage = {kind: "disk", ok: true, last_error: null, system_card: false}; }, async () => { const t = $(".salud")?.innerText || ""; assert(!/microSD/.test(t), "datos en USB sin aviso: " + t); });
  });

  await test("mensajes: mensaje vacio o espacios bloquea guardar y texto valido se guarda", async () => {
    const before = await get("rules"), f0 = window.fetch;
    let posts = 0;
    try {
      await post("rules", {rules: []}); await abrir("reglas");
      await agregarParaTest("Agregar regla"); await sleep(100);
      const card = $(".added"), text = campo(card, "mensaje");
      const button = guardarPantalla();
      window.fetch = (u, o) => { if (String(u).includes("/cp/api/rules") && o && o.method === "POST") posts++; return f0(u, o); };
      assert(button.disabled, "mensaje vacio permite guardar"); button.click();
      assert(posts === 0, "se envio una regla con mensaje vacio");
      text.value = "   "; text.dispatchEvent(new Event("input", {bubbles:true}));
      assert(button.disabled && text.getAttribute("aria-invalid") === "true", "espacios pasan la validacion");
      assert(card.textContent.includes('"Hacer" avisar: falta el texto'), "falta explicacion junto al mensaje");
      text.value = "Aviso de la sala"; text.dispatchEvent(new Event("input", {bubbles:true}));
      assert(!button.disabled && !text.hasAttribute("aria-invalid"), "texto valido no habilita guardar");
      await guardar(); assert(posts === 1, "guardado valido no produjo exactamente un pedido");
      assert((await get("rules")).rules[0].do[0].text === "Aviso de la sala", "texto guardado distinto");
    } finally { window.fetch = f0; await post("rules", before); }
  });

  await test("estado: un botón con foco lo conserva al refrescarse cada 2 s", async () => {
    await abrir("estado");
    const b = await until(() => $$("#app button").find((x) => !x.disabled && visible(x) && !x.closest("details:not([open])")), "un botón habilitado y desplegado en Estado");
    const texto = b.textContent;
    b.focus();
    await sleep(2600);
    const act = document.activeElement;
    assert(act && act.tagName === "BUTTON" && act.textContent === texto, "el foco del botón «" + texto + "» se perdió a los 2,6\u00a0s (ahora en " + (act?.tagName || "nada") + ")");
  });

  // La web no miente cuando el master no contesta (hora estimada, POST sin respuesta, export con 404/507).
  await test("hora: estimada (time.est) va con ≈ y clase propia", async () => {
    const f0 = window.fetch;
    window.fetch = async (u, o) => {
      const r = await f0(u, o);
      if (!String(u).endsWith("/cp/api/state")) return r;
      const j = await r.json(); j.time = {...j.time, est: true};
      return new Response(JSON.stringify(j), {status: 200});
    };
    try {
      await abrir("estado");
      await until(() => /^≈ \d\d:\d\d$/.test($("#hora").textContent) && $("#hora").classList.contains("estimada"), "hora estimada sin ≈ ni clase", 8000);
    } finally { window.fetch = f0; }
  });

  await test("hora: sin conexión el reloj sigue con ≈ y la marca lo dice en el título", async () => {
    const f0 = window.fetch;
    await abrir("estado");
    await until(() => /^\d\d:\d\d$/.test($("#hora").textContent), "hora inicial", 8000);
    window.fetch = (u, o) => String(u).endsWith("/cp/api/state") ? Promise.reject(new TypeError("Failed to fetch")) : f0(u, o);
    try {
      await until(() => /^≈ \d\d:\d\d$/.test($("#hora").textContent) && /Sin conexión/.test($("#hora").title), "hora sin conexión sin ≈ ni marca", 8000);
    } finally { window.fetch = f0; }
  });

  await test("luces: el próximo encendido o apagado aparece una sola vez en Estado (la línea «Las luces se apagan en …»)", async () => {
    await conEstado((fx) => { fx.light.mode = "schedule"; fx.light.next_on_s = 3600; fx.light.next_off_s = 7200; }, async () => {
      await until(() => $(".phase-card"), "la tarjeta de fase en Estado", 8000);
      // La línea «Las luces se apagan en …» se conserva a propósito: debe aparecer una sola vez.
      assert($$("[data-proxima-luz]").length === 1, "la línea de próxima luz no aparece una sola vez: " + $$("[data-proxima-luz]").length);
    });
  });

  await test("luces: Estado muestra cómo termina la franja sin hora confiable", async () => {
    for (const [valid, est, next, texto] of [[false, false, 90, "Apagado de luces en"],
                                              [true, true, -1, "Luces en espera de hora confiable"]]) {
      await conEstado((fx) => {
        Object.assign(fx.time, {valid, est});
        Object.assign(fx.light, {mode: "schedule", state: next > 0 ? "on" : "off", next_off_s: next});
        fx.outputs = [];
      }, async () => {
        await until(() => $(".phase-card"), "la tarjeta de fase en Estado");
        assert($(".phase-card").textContent.includes(texto), "falta " + texto);
        assert(!$(".phase-card").textContent.includes("Luces fuera del horario"), "compara contra hora estimada");
      });
    }
  });

  // Las preferencias de portada guardadas en el navegador pueden venir de una versión sin esta tarjeta y ocultarla:
  // el test parte sin preferencias y restaura las que había.
  const sinPreferencias = async (fn) => {
    const claves = Object.keys(localStorage).filter((k) => k.startsWith("cp-preferencias"));
    const antes = claves.map((k) => [k, localStorage.getItem(k)]);
    claves.forEach((k) => localStorage.removeItem(k));
    try { await fn(); } finally { antes.forEach(([k, v]) => localStorage.setItem(k, v)); }
  };

  await test("estado: un pendiente de reglas sin avisos activos no imprime null", async () => {
    const rules = {rules: [{id: "falta", name: "Regla con sensor pendiente", enabled: true,
      when: {kind: "sensor", key: "ausente/temp", compare: "above", value: 25}, if: [],
      do: [{kind: "notify", text: "Temperatura alta"}]}]};
    await conEstado(() => {}, async () => {
      const pendientes = await until(() => $('[data-arranque-reglas]'), "el pendiente de la regla");
      const card = pendientes.closest(".avisos");
      assert(pendientes.textContent.includes("Regla con sensor pendiente"), "falta el nombre de la regla");
      assert(!/\bnull\b/.test(card.innerText) && !card.querySelector(".avisos-activos"), card.innerText);
    }, "estado", {rules, alerts: {active: [], history: []}});
  });

  await test("estado: sin avisos activos el texto es de vacío (class empty), no nota", () => sinPreferencias(async () => {
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/alerts")
      ? Promise.resolve(new Response(JSON.stringify({active: [], history: []}), {status: 200, headers: {"Content-Type": "application/json"}}))
      : f0(u, o);
    try {
      await conEstado(() => {}, async () => {
        const card = await until(() => tarjeta("Avisos"), "la tarjeta Avisos en Estado");
        const p = await until(() => $$("p", card).find((x) => x.textContent === "Sin alarmas activas"), "el texto de sin avisos");
        assert(p.classList.contains("empty") && !p.classList.contains("nota"), "clase: " + p.className);
      });
    } finally { window.fetch = f0; }
  }));

  await test("notas: el contador N/512 cuenta bytes UTF-8 y más de 512 deja Guardar deshabilitado", async () => {
    await conEstado(() => {}, async () => {
      const card = await until(() => tarjeta("Notas"), "la tarjeta Notas en Estado");
      const area = $("textarea", card), cuenta = () => $(".notas-cuenta", card), guardar = $("button", card);
      const escribir = (t) => { area.value = t; area.dispatchEvent(new Event("input")); };
      // El borrador de la nota sobrevive al cambio de pantalla: se vacía al salir para no pisar otros tests.
      try {
        escribir("");
        assert(cuenta() && !cuenta().hidden && cuenta().textContent === "0/512", "vacío: el contador no muestra 0/512 (" + (cuenta() && cuenta().textContent) + ")");
        escribir("a".repeat(600));
        assert(cuenta().textContent === "600/512" && cuenta().classList.contains("warn") && guardar.disabled, "600: " + cuenta().textContent + " disabled=" + guardar.disabled);
        escribir("a".repeat(10));
        assert(cuenta().textContent === "10/512" && !cuenta().classList.contains("warn") && !guardar.disabled, "10: " + cuenta().textContent);
        escribir("\u{1F600}");
        assert(cuenta().textContent === "4/512", "un emoji tiene que contar 4: " + cuenta().textContent);
      } finally { escribir(""); }
    });
  });

  await test("estado: la métrica VPD se rotula «VPD de hoja» sólo mientras se usa (leaf_offset_now distinto de 0); si no, «VPD»", async () => {
    // leaf_offset_now es el offset de la sala con las luces prendidas; a oscuras (o con offset 0) viene en 0.
    for (const [offset, esperado] of [[-2, "VPD de hoja"], [0, "VPD"]]) {
      await conEstado((fx) => {
        fx.leaf_offset_now = offset;
        fx.controllers = [{id: "vpd", variable: "vpd", active: true, why: "demand", no_data: false, value: 1.339, target: 1.1}];
      }, async () => {
        const etiqueta = await until(() => $(".metric.vpd .metric-label"), "la métrica VPD en Estado");
        assert(etiqueta.textContent.trim() === esperado, "leaf_offset_now " + offset + ": rótulo «" + etiqueta.textContent.trim() + "», se esperaba «" + esperado + "»");
      }, "estado", {controllers: {controllers: [{id: "vpd", variable: "vpd", enabled: true, band: 0.15}]}});
    }
  });

  await test("pausa de avisos: Estado → Avisos lista el equipo en pausa con hasta cuándo", () => sinPreferencias(async () => {
    const real = (await get("devices")).devices.find((d) => d.id === "potencia");
    const fin = new Date(); fin.setHours(18, 0, 0, 0);
    await conEstado(() => {}, async () => {
      const lista = await until(() => $(".avisos-pausados"), "la lista de equipos en pausa");
      assert(/Potencia · avisos pausados hasta 18:00/.test(lista.textContent), "lista (nombre visible, no el ID): " + lista.textContent);
    }, "estado", {devices: {devices: [{...real, watch_paused: true, watch_pause_until: Math.floor(fin.getTime() / 1000)}]}});
  }));
