// Ejecuta los sondeos reales de la vista sin esperar sus intervalos de 2 o 5 s.
const conSondeos146 = async (fn) => {
  const intervalo = window.setInterval, demora = window.setTimeout;
  const ticks = [];
  const capturar = (original, repetido) => (cb, ms, ...args) => {
    if (ms === STATE_MS || ms === 5000) ticks.push({cb, repetido});
    return original(cb, ms, ...args);
  };
  window.setInterval = capturar(intervalo, true);
  window.setTimeout = capturar(demora, false);
  try {
    await fn(async () => {
      for (const tick of [...ticks]) {
        if (!tick.repetido) ticks.splice(ticks.indexOf(tick), 1);
        await tick.cb();
      }
      await sleep(180);
    });
  } finally {
    window.setInterval = intervalo;
    window.setTimeout = demora;
  }
};

await test("redibujado: Estado sostiene Renombrar sin foco y conserva selección de la nota", async () => {
  await conSondeos146(async (tick) => {
    await abrir("estado");
    const mediciones = await until(() => $('details[data-portada="sensores"]'), "Más mediciones");
    mediciones.open = true;
    const boton = $("button[title=Renombrar]", mediciones);
    assert(boton, "falta Renombrar en Más mediciones");
    await clic(boton);
    const nombre = $(".punto-nombre-editor:not([hidden]) input");
    await escribir(nombre, "Canopia del fondo");
    nombre.blur();
    await tick();
    assert(nombre.isConnected && visible(nombre) && nombre.value === "Canopia del fondo", "el sondeo cerró Renombrar");
    await clic($("button.ghost", nombre.closest(".punto-nombre-editor")));
    const notas = await until(() => $("#app details[data-notas]"), "Notas");
    notas.open = true;
    const nota = $("#app textarea[data-draft=nota]");
    await escribir(nota, "Nota con cursor");
    nota.focus();
    nota.setSelectionRange(3, 8, "backward");
    await tick();
    assert(document.activeElement === nota && nota.selectionStart === 3 && nota.selectionEnd === 8 && nota.selectionDirection === "backward", "el sondeo movió el cursor");
  });
});

await test("redibujado: el aviso de calibración de CO₂ sigue tras el sondeo", async () => {
  const catalogo = await get("devices");
  const clima = catalogo.devices.find((d) => d.id === "clima1");
  clima.diagnostics = [...(clima.diagnostics || []), {name: "Calibracion CO2", entity: "text_sensor/Calibracion CO2", value: "sin calibrar"}];
  await conSondeos146(async (tick) => {
    await conEstado(() => {}, async () => {
      await until(() => $$("#app .salud .notice").some((n) => n.textContent.includes("sin calibrar")), "aviso de calibración");
      await tick();
      assert($$("#app .salud .notice").some((n) => n.textContent.includes("sin calibrar")), "el sondeo se llevó el aviso");
    }, "estado", {devices: catalogo});
  });
});

await test("redibujado: Control actualiza el manual de CO₂ y Ver origen conservando sus nodos", async () => {
  await conSondeos146(async (tick) => {
    await conEstado((st) => {
      st.outputs = [{key: "potencia/co2", manual: true, owner: "manual", manual_remaining_s: 90, on: false, observed: false, manual_cmd: {on: false}}];
      st.co2_guard = {};
    }, async (st) => {
      const fila = await until(() => $(".manual-activa"), "manual de CO₂");
      await clic($('[data-modo="ON"]', fila));
      const segundos = $(".co2-plazo input", fila);
      segundos.focus();
      await escribir(segundos, 81);
      const quien = $(".quien-salidas");
      quien.open = true;
      const enlace = await until(() => $(".quien-lista a"), "enlace de origen");
      const origen = enlace.getAttribute("href");
      st.outputs[0].manual_cmd.on = true;
      st.outputs[0].manual_remaining_s = 180;
      await tick();
      const manualConservado = fila.isConnected && document.activeElement === segundos && visible(segundos) && segundos.value === "81";
      const estadoActualizado = $('[data-modo="ON"]', fila).getAttribute("aria-pressed") === "true" && !fila.classList.contains("por-vencer");
      enlace.focus();
      st.outputs[0].owner = "regla";
      st.outputs[0].cause = "regla:r-test";
      await tick();
      assert(manualConservado && estadoActualizado, "se sustituyó el manual, se perdió el editor o quedó viejo");
      assert(document.activeElement === enlace && origen !== enlace.getAttribute("href") && enlace.hash.includes("r-test"), "Ver origen perdió identidad, foco o destino");
    }, "control/ambiente");
  });
});

await test("redibujado: Luces conserva ajustes al cortar y reanudar alimentación", async () => {
  const fx = getsLuces({room: salaBase({light_power_key: "pot/lamparas"}), devices: [dimmer()],
    light: {state: "on", power: {key: "pot/lamparas", maintenance: false}}, outputs: [salidaDim(true)]});
  await abrirLuces(fx, async () => {
    const modo = $("#app select[aria-label=Modo]");
    modo.closest("details").open = true;
    modo.value = "sensor";
    modo.dispatchEvent(new Event("change", {bubbles: true}));
    // «Alimentación y dimmer» va plegada: Cortar y Reanudar viven dentro.
    (await until(() => $("#app details[data-alimentacion-dimmer]"), "Alimentación y dimmer")).open = true;
    await clic($("[data-cortar]"));
    await clic(await until(() => $("#app [data-confirmar] button.danger"), "confirmación del corte"));
    await until(() => visible($("[data-reanudar]")), "botón Reanudar");
    assert(modo.isConnected && modo.value === "sensor" && pendiente(), "el corte descartó los ajustes");
    await clic($("[data-reanudar]"));
    await until(() => visible($("[data-cortar]")), "botón Cortar");
    assert(modo.isConnected && modo.value === "sensor" && pendiente(), "reanudar descartó los ajustes");
  }, (ruta, body) => {
    if (ruta === "light/maintenance") fx.state.light.power.maintenance = body.on;
  });
});

await test("redibujado: el cambio de fase conserva el nivel y sólo lo envía al aplicar", async () => {
  const fx = getsLuces({devices: [dimmer()], light: {state: "on", phase_override_pct: null, level_pct: 90}, outputs: [salidaDim(true)]});
  await conSondeos146(async (tick) => {
    await abrirLuces(fx, async (posts) => {
      const nivel = $("[data-nivel-temporal-pct]");
      assert(nivel, "falta el nivel temporal");
      await escribir(nivel, 73);
      fx.state.phase = "flora";
      fx.state.light.level_pct = 55;
      await tick();
      assert(nivel.value === "73" && !posts.some((x) => x.path === "light/level"), "el cambio de fase pisó o aplicó el nivel");
      await clic($("[data-nivel-temporal] button"));
      assert(posts.some((x) => x.path === "light/level" && x.body.phase === "flora" && x.body.pct === 73), "el nivel confirmado no salió para la fase nueva");
    });
  });
});

await test("redibujado: Aire conserva el mando editado al plegarlo y refresca el que sigue limpio", async () => {
  const datos = aire143("BGH");
  const ajustes = datos.devices.devices[0].settings;
  ajustes.push({entity: "number/Consigna", kind: "number", value: 23, min: 18, max: 28, step: 1},
    {entity: "select/Ventilador", kind: "select", value: "Auto", options: ["Auto", "Low"]});
  await conSondeos146(async (tick) => {
    await conEstado(mod143(""), async () => {
      const modo = $$("#app select").find((s) => [...s.options].some((o) => o.value === "phase"));
      const cambiarModo = (valor) => { modo.value = valor; modo.dispatchEvent(new Event("change", {bubbles: true})); };
      cambiarModo("manual");
      const temperatura = $('.aire-manual [data-aire-manual="number/Consigna"]');
      assert(temperatura, "falta el mando de consigna");
      await escribir(temperatura, 25);
      cambiarModo("phase");
      ajustes.at(-2).value = 22;
      ajustes.at(-1).value = "Low";
      await tick();
      cambiarModo("manual");
      assert(temperatura.value === "25" && $('.aire-manual [data-aire-manual="select/Ventilador"]').value === "Low", "el sondeo pisó el mando editado o dejó viejo el limpio");
    }, "aire", datos);
  });
});

await test("redibujado: cambiar sólo la consulta conserva el borrador de Tareas", async () => {
  await abrir("control/tareas");
  await nuevaTarea();
  const campo = $(".tareas-editor input[type=text], .tareas-editor input:not([type])");
  assert(campo, "falta el campo de tarea");
  await escribir(campo, "Borrador de tarea");
  assert(pendiente(), "la tarea no quedó pendiente");
  location.hash = "#control/tareas?origen=estado";
  await sleep(250);
  assert(campo.isConnected && campo.value === "Borrador de tarea" && pendiente(), "la consulta descartó el borrador");
});

await test("redibujado: Estado reintenta su carga inicial y los límites cuando vuelve el master", async () => {
  const fetchReal = window.fetch, limitesAntes = LIM;
  let caido = true;
  LIM = null;
  window.fetch = (url, opt) => caido && /\/cp\/api\/(state|limits)$/.test(String(url))
    ? Promise.reject(new TypeError("desconectado")) : fetchReal(url, opt);
  try {
    await cargarLimites();
    pendiente = null;
    history.replaceState(null, "", "#estado");
    go();
    await until(() => $$("#app button").some((b) => b.textContent === "Reintentar"), "el error inicial");
    caido = false;
    await api("state");
    await until(() => $("#app textarea[data-draft=nota]") && LIM?.atajo_minutos, "Estado y límites tras reconectar", 4500);
  } finally { window.fetch = fetchReal; LIM = limitesAntes; }
});

await test("redibujado: un equipo nuevo arriba conserva la fila visible", async () => {
  const {devices} = await get("devices");
  const normal = devices.find((d) => d.id === "clima1");
  const catalogo = {devices: Array.from({length: 20}, (_, i) => ({...normal, id: "prueba" + i}))};
  await conSondeos146(async (tick) => {
    await conEstado(() => {}, async () => {
      const fila = () => $('[data-device-id="prueba9"]');
      $$("#app details").forEach((d) => { d.open = false; });
      const antes = fila();
      antes.scrollIntoView({block: "start"});
      const y = antes.getBoundingClientRect().top;
      catalogo.devices.unshift({...normal, id: "prueba-nueva", status: "new"});
      await tick();
      assert($('[data-device-id="prueba-nueva"]'), "el sondeo no incorporó el equipo nuevo");
      assert(Math.abs(fila().getBoundingClientRect().top - y) <= 2, "el alta desplazó la fila visible");
    }, "dispositivos", {devices: catalogo});
  });
});

await test("redibujado: Equipos conserva el plazo abierto de CO₂ mientras actualiza el reporte", async () => {
  await conSondeos146(async (tick) => {
    await conEstado((st) => { st.co2_guard = {}; }, async (st) => {
      $$("#app details").forEach((d) => { d.open = false; });
      const fila = await until(() => $('[data-output-key="potencia/co2"]'), "la salida de CO₂");
      fila.closest("details.equipo").open = true;
      await clic($('[data-modo="ON"]', fila));
      const segundos = $(".co2-plazo input", fila);
      assert(visible(segundos), "falta el editor abierto de segundos");
      await escribir(segundos, 47);
      st.outputs.find((o) => o.key === "potencia/co2").observed = true;
      await tick();
      assert(segundos.isConnected && visible(segundos) && segundos.value === "47", "el sondeo cerró el plazo de CO₂");
    }, "dispositivos");
  });
});
