// Elegir otro sensor en Estado, comparar sensores en Gráficos y lo que se lee sin abrir nada: la marca, qué mide cada ambiente,
// el CO₂ sin calibrar junto al número, el plan antes del historial y las reglas en una frase.
{
  const limpio = (el) => (el?.textContent || "").replace(/\u00a0/g, " ").trim();
  const cambiar = async (sel, valor) => { sel.value = valor; sel.dispatchEvent(new Event("change", {bubbles: true})); await sleep(50); };
  const conSeries = (sensores) => (j) => ({...j, series: Object.fromEntries(sensores.map((x) => [x.key, [[j.to - 2 * j.bucket_s, x.value], [j.to - j.bucket_s, x.value + 0.2]]]))});

  await test("Estado: se elige otro sensor, se juzga contra el mismo objetivo y al volver está el de la sala", async () => {
    const sensores = p13Sensores().map((x) => x.key === "clima-b/sht3x_45/temp" ? {...x, value: 29} : x);
    try {
      await conEstado((fx) => {
        fx.sensors = sensores; fx.phase = "prueba"; fx.shortcut = {active: false};
        fx.controllers = [{id: "amb", variable: "temp", active: true, why: "in_band", no_data: false, value: 24, target: 24}];
      }, async () => {
        const temp = () => $(".metric.temp"), selector = () => $("[data-sensor-estado]");
        await until(() => temp() && selector(), "el selector de sensor");
        assert(selector().getBoundingClientRect().height >= 44, "el selector no llega a 44 px: " + selector().getBoundingClientRect().height);
        assert(limpio($(".valor", temp())).startsWith("24") && temp().dataset.estado === "ok", "no abre con el de la sala: " + limpio(temp()));
        await cambiar(selector(), "clima-b/sht3x_45");
        await until(() => limpio($(".valor", temp())).startsWith("29"), "la lectura del otro sensor");
        assert(temp().dataset.estado === "bad" && /24/.test(limpio($("[data-objetivo]", temp()))), "no se juzga contra el objetivo: " + temp().dataset.estado + " · " + limpio(temp()));
        assert($("[data-punto-sala]").dataset.puntoSala === "clima-b/sht3x_45" && $(".curva", temp()).dataset.curva === "clima-b/sht3x_45/temp", "la curva no es la del sensor elegido");
        await cambiar(selector(), "clima-a/sht3x_44");
        await until(() => limpio($(".valor", temp())).startsWith("24") && temp().dataset.estado === "ok", "volver al de la sala");
      }, "estado", {devices: p13Dos, controllers: {controllers: [{id: "amb", name: "Prueba", variable: "temp", enabled: true, band: 1, source: {op: "single", points: ["clima-a/sht3x_44"]},
        targets: [{phase: "prueba", day: 24, night: 24}], outputs: [], pulse_s: 5, wait_s: 120}]}});
    } finally { sensorEstado = null; }
  });

  await test("Gráficos: «Comparar» es una opción al final de las mediciones; prende los sensores, se suman o se sacan y al apagarla queda uno", async () => {
    const sensores = p13Sensores();
    // Uno retirado, sólo con historial, se ofrece pero no se prende solo.
    const catalog = ["temp", "rh"].map((v) => ({key: "clima-viejo/sht3x_44/" + v}));
    await p13Graficos({mod: (fx) => { fx.sensors = sensores; }, data: (j) => ({...j, catalog}), historia: conSeries(sensores)}, async () => {
      const boton = await until(() => $("[data-comparar]"), "la opción Comparar"), puntos = () => graficosApp.sesion.seleccion.puntos;
      const lineas = () => $$('path.gu-linea[data-serie$="/temp"]').length, sensor = (p) => $(`[data-sensor="${p}"]`), fila = () => $("[data-comparar-sensores]");
      assert(boton === boton.parentElement.lastElementChild && boton.getAttribute("aria-pressed") === "false" && !visible(fila()), "no arranca apagada al final de las mediciones");
      assert(boton.getBoundingClientRect().height >= 44, "Comparar no llega a 44 px");
      await clic(boton);
      await until(() => lineas() === 2, "una línea por sensor");
      assert(visible(fila()) && $$("[data-sensor]").length === 3 && sensor("clima-viejo/sht3x_44").getAttribute("aria-pressed") === "false" && $("[data-comparar]").getAttribute("aria-pressed") === "true", "no ofrece los sensores: " + puntos());
      await clic(sensor("clima-a/sht3x_44"));
      await until(() => lineas() === 1, "sacar un sensor");
      assert(puntos().join() === "clima-b/sht3x_45" && sensor("clima-a/sht3x_44").getAttribute("aria-pressed") === "false", "no sacó el que se tocó: " + puntos());
      await clic(sensor("clima-a/sht3x_44"));
      await until(() => lineas() === 2, "sumar un sensor");
      await clic($("[data-comparar]"));
      await until(() => lineas() === 1 && !visible(fila()), "volver a un solo sensor");
      assert(puntos().length === 1, "quedaron varios sensores: " + puntos());
    });
  });

  await test("Gráficos: con cinco Clima el quinto avisa el tope y no saca al CO₂", async () => {
    const ids = ["clima-a", "clima-b", "clima-c", "clima-d", "clima-e"], co2 = {key: "co2-a/co2", value: 900, age_s: 3};
    const sensores = [...ids.flatMap((id, i) => [{key: id + "/sht3x_44/temp", value: 24 + i, age_s: 3}, {key: id + "/sht3x_44/rh", value: 60 + i, age_s: 3}]), co2];
    await p13Graficos({mod: (fx) => { fx.sensors = sensores; }, data: (j) => ({...j, catalog: []}), devices: {devices: ids.map((id) => p13Clima(id, "sht3x_44"))}, historia: conSeries(sensores)}, async () => {
      await clic(await until(() => $('[data-medida="co2"]'), "la medición CO₂"));
      await clic($("[data-comparar]"));
      const prendidos = () => $$('[data-sensor][aria-pressed="true"]'), clima = () => graficosApp.sesion.seleccion.puntos.filter((p) => p.startsWith("clima"));
      await until(() => prendidos().length > 1, "la comparación");
      for (const id of ids) { const b = $(`[data-sensor="${id}/sht3x_44"]`); if (b.getAttribute("aria-pressed") === "false") await clic(b); }
      assert(clima().length === 4 && /Hasta 4 sensores/.test($("[data-selector-status]").textContent), "el quinto entró o no se avisó: " + clima() + " · " + $("[data-selector-status]").textContent);
      assert(graficosApp.sesion.seleccion.keys.includes("co2-a/co2"), "comparar sacó el CO₂: " + graficosApp.sesion.seleccion.keys);
    });
  });

  await test("Estado y Control: el equipo abierto no toca al siguiente, «Hoy en objetivo» va en su línea y agregar no ocupa toda la fila", async () => {
    const angosto = {day_in: 60, day_total: 80, night_in: 0, night_total: 0};
    await conEstado((fx) => {
      fx.sensors = [{key: "clima/rh", value: 60, age_s: 1}];
      fx.controllers = [{id: "amb", variable: "rh", active: true, why: "in_band", no_data: false, value: 60, target: 60}];
    }, async () => {
      const linea = await until(() => $('[data-control="amb"] .control-pie [data-en-banda]'), "«Hoy en objetivo»");
      const pie = linea.closest(".control-pie").getBoundingClientRect(), caja = linea.getBoundingClientRect();
      assert(Math.abs(caja.left - pie.left) < 1 && Math.abs(caja.width - pie.width) < 1, "comparte la línea: " + caja.left + "/" + caja.width + " de " + pie.width);
      const alta = $("details.alta-editor"), a = alta.getBoundingClientRect(), padre = alta.parentElement.getBoundingClientRect();
      assert(a.height >= 44, "agregar mide menos de 44 px: " + a.height);
      if (innerWidth >= 900) assert(a.width < padre.width / 2, "agregar cruza la pantalla: " + a.width + " de " + padre.width);
    }, "controladores", {controllers: {controllers: [{id: "amb", name: "Prueba", variable: "rh", enabled: true, band: 6, source: {op: "single", points: ["clima"]}, targets: [], outputs: [], pulse_s: 5, wait_s: 120, today: angosto}]}});
    const fila = h("details", {class: "salida", open: true}, h("summary", {}, "Equipo"), h("div", {class: "salida-acciones"}, h("button", {}, "Pasar a «Ver más»")));
    $("#app").append(fila);
    const aire = fila.getBoundingClientRect().bottom - $("button", fila).getBoundingClientRect().bottom; fila.remove();
    assert(aire >= 8, "el último botón toca la línea de abajo: " + aire + " px");
  });

  await test("CO₂ sin calibrar: se lee junto al número en Estado y en Ambiente aunque se cierre el aviso; calibrado, no", async () => {
    const equipo = (value) => ({devices: [{id: "co2", label: "CO₂", status: "confirmed", room: "Sala", driver: "esphome", kind: "clima", host: "127.0.0.1", port: 9313, seen: [], settings: [], silent: false, alive: true,
      diagnostics: [{entity: "text_sensor/Calibracion CO2", name: "Calibracion CO2", value}], links: [{entity: "sensor/CO2", key: "co2/co2", role: ""}]}]});
    const mod = (fx) => {
      fx.sensors = [...p13Sensores().slice(0, 2), {key: "co2/co2", value: 900, age_s: 1}]; fx.light = {...(fx.light || {}), state: "on"};
      fx.controllers = [{id: "gas", variable: "co2", active: true, why: "in_band", no_data: false, value: 900, target: 900}];
    };
    const controllers = {controllers: [{id: "gas", name: "Gas", variable: "co2", enabled: true, band: 100, source: {op: "single", points: ["co2"]}, targets: [], outputs: [], pulse_s: 5, wait_s: 120}]};
    const cerrados = avisosCerrados();
    try {
      for (const [valor, dice] of [["sin calibrar", true], ["ok", false]]) {
        await conEstado(mod, async () => {
          const m = await until(() => $(".metric.co2"), "la tarjeta de CO₂");
          if (dice) {
            const aviso = await until(() => $$(".salud > *").find((x) => /sin calibrar/.test(x.textContent)), "el aviso");
            await clic($("[data-cerrar-aviso]", aviso));
            await until(() => !$$(".salud > *").some((x) => /sin calibrar/.test(x.textContent)), "cerrar el aviso");
          }
          assert((limpio($("[data-nota-metrica]", $(".metric.co2"))) === "sin calibrar") === dice, valor + ": Estado dice «" + limpio(m) + "»");
          const tarjeta = $(".metric.co2"), marca = $(".marca-estado", tarjeta), tono = h("i", {style: "color:var(" + (dice ? "--warn" : "--ok") + ")"});
          tarjeta.append(tono);
          const esperado = getComputedStyle(tono).color; tono.remove();
          const dibujo = icono(dice ? "alerta" : "check", "small").innerHTML;
          assert(tarjeta.dataset.estado === "ok", valor + ": el número dejó de seguir al objetivo: " + tarjeta.dataset.estado);
          assert($("svg", marca).innerHTML === dibujo && getComputedStyle(marca).color === esperado, valor + ": la marca es " + marca.outerHTML);
        }, "estado", {devices: equipo(valor), controllers});
        await conEstado(mod, async () => {
          const ahora = await until(() => { const x = $('[data-control="gas"] .control-ahora'); return x && /900/.test(x.textContent) ? x : null; }, "la lectura en Ambiente");
          assert(/sin calibrar/.test(ahora.textContent) === dice, valor + ": Ambiente dice «" + limpio(ahora) + "»");
        }, "controladores", {devices: equipo(valor), controllers});
      }
    } finally { guardarAvisosCerrados(cerrados); }
  });

  await test("Ambiente: dice qué mide junto al número, salvo que ya lo diga el nombre, y qué prende el interruptor", async () => {
    const uno = (id, name) => ({id, name, variable: "vpd", enabled: true, band: 0.2, source: {op: "single", points: ["clima-a/sht3x_44"]}, targets: [], outputs: [], pulse_s: 5, wait_s: 120});
    await conEstado((fx) => {
      fx.sensors = p13Sensores();
      fx.controllers = ["a", "b"].map((id) => ({id, variable: "vpd", active: true, why: "in_band", no_data: false, value: 1.3, target: 1.3}));
    }, async () => {
      const ahora = (id) => limpio($(`[data-control="${id}"] .control-ahora`));
      await until(() => /1,3/.test(ahora("a")) && /1,3/.test(ahora("b")), "las dos lecturas");
      assert(/^VPD 1,3/.test(ahora("a")) && !/VPD/.test(ahora("b")), "«" + ahora("a") + "» y «" + ahora("b") + "»");
      const interruptor = $('[data-control="a"] .control-interruptor');
      assert(limpio(interruptor) === "Automático" && $("input", interruptor).getAttribute("aria-label") === "Control automático", "el interruptor no dice qué prende: " + limpio(interruptor));
    }, "controladores", {devices: p13Dos, controllers: {controllers: [uno("a", "Deshumedificador"), uno("b", "VPD de la carpa")]}});
  });

  await test("en el celular arriba dice Canopilot y después la sala, en un renglón", async () => {
    await abrir("estado");
    const marca = $(".brand-room"), sala = $(".brand-name"), a = marca.getBoundingClientRect(), b = sala.getBoundingClientRect();
    assert(visible(marca) && limpio(marca) === "Canopilot" && a.right <= b.left + 1 && Math.abs(a.top + a.height / 2 - b.top - b.height / 2) < 4, "marca " + JSON.stringify(a) + ", sala " + JSON.stringify(b));
    const antes = sala.textContent;
    try {
      sala.textContent = "Sala de floración del fondo con nombre larguísimo";
      assert(document.documentElement.scrollWidth <= innerWidth && sala.getBoundingClientRect().height < 30, "un nombre largo rompe la barra");
    } finally { sala.textContent = antes; }
  });

  await test("Fases: el plan va antes que el historial, los ciclos anteriores, el ciclo nuevo y compartir", async () => {
    await abrir("fases");
    const plan = await until(() => $(".fase-ajustes"), "el plan");
    for (const q of ["[data-ciclos-anteriores]", "[data-ciclo-cierre]", "[data-plantilla-ciclo]"])
      assert(plan.compareDocumentPosition($(q)) & Node.DOCUMENT_POSITION_FOLLOWING, q + " quedó antes del plan");
  });

  await test("reglas: el corrimiento de las luces se lee en orden", async () => {
    const frase = (light, offset_min) => fraseRegla({when: {kind: "light", light, offset_min}, if: [], do: [{kind: "notify", text: "x"}]}).replace(/\u00a0/g, " ");
    for (const [light, min, texto] of [["off", 2, "2 min después de que se apagan las luces: "], ["on", 5, "5 min después de que se prenden las luces: "], ["off", -15, "15 min antes de que se apaguen las luces: "],
      ["on", -3, "3 min antes de que se prendan las luces: "], ["on", 0, "Cuando las luces se prenden: "]])
      assert(frase(light, min).startsWith(texto), "«" + frase(light, min) + "»");
  });
}
