  const contrasteBandaGrafico = (fg, bg, opacidad) => {
    const canales = (c) => c.match(/[\d.]+/g).map(Number);
    const fondo = canales(bg), trazo = canales(fg), alpha = (trazo[3] ?? 1) * opacidad;
    const compuesto = fondo.slice(0, 3).map((x, i) => trazo[i] * alpha + x * (1 - alpha));
    const luminancia = (rgb) => rgb.slice(0, 3).map((v) => {
      const x = v / 255;
      return x <= 0.04045 ? x / 12.92 : ((x + 0.055) / 1.055) ** 2.4;
    }).reduce((suma, x, i) => suma + x * [0.2126, 0.7152, 0.0722][i], 0);
    const a = luminancia(compuesto), b = luminancia(fondo);
    return (Math.max(a, b) + 0.05) / (Math.min(a, b) + 0.05);
  };

  const conGraficosUxC = async (responder, fn, pantalla = "graficos") => {
    const sesion = graficosApp.sesion;
    const anterior = {...sesion};
    const estado = await get("state"), room = estado.room || "cuarto";
    const pref = leerPreferencias(room);
    const keys = ["clima/temp", "clima/rh", "clima/vpd"];
    try {
      await limpiarGrafico();
      sesion.intervalo = null;
      sesion.horas = 6;
      await conHistoria(responder, (pedidos) => fn(room, pedidos), pantalla, {
        state: (st) => ({...st, controllers: [], outputs: [...st.outputs.filter((o) => o.key !== "potencia/co2"),
          {key: "potencia/co2", on: false, observed: true, role: "co2_valvula"}],
          sensors: keys.map((key, i) => ({key, value: [24, 55, 1.25][i], age_s: 1}))}),
        data: () => ({keys})
      }, {seleccionInicial: true});
    } finally {
      generation++;
      clearInterval(timer);
      graficosApp.salir();
      Object.assign(sesion, anterior);
      escribirPreferencias(room, pref);
    }
  };

  await test("gráficos: VPD inicial, selección guardada y enlace desde Estado", async () => {
    await conGraficosUxC(completa, async (room) => {
      const dibujadas = () => franjas().map((g) => g.dataset.variable).join();
      await abrir("graficos");
      await until(() => $("svg.grafico-u"), "el gráfico inicial");
      // El diseño nuevo abre con temperatura, humedad y VPD del punto general.
      assert(dibujadas() === "temp,rh,vpd" && $('path[data-serie="clima/temp"]'), "selección inicial: " + dibujadas());
      assert(leerPreferencias(room).ultima === null, "la selección inicial se guardó sin elegirla");
      await clic(chipSenal("clima/rh"));
      await until(() => dibujadas() === "temp,vpd", "la curva elegida");
      const ultima = JSON.stringify(leerPreferencias(room).ultima);
      assert(JSON.parse(ultima)?.keys.join() === "clima/temp,clima/vpd", "no se guardó la elección de Temperatura y VPD");

      await abrir("estado");
      graficosApp.sesion.seleccion = null; // Como otra carga de la aplicación, con la elección en almacenamiento.
      await abrir("graficos");
      await until(() => $("svg.grafico-u"), "el gráfico con preferencias");
      assert(dibujadas() === "temp,vpd", "la elección guardada perdió prioridad: " + dibujadas());

      await abrir("estado");
      const valor = $(".metric.vpd .valor");
      assert(valor, "falta el valor de VPD en Estado");
      await clic(valor);
      await until(() => $("svg.grafico-u"), "la curva abierta desde Estado");
      assert(dibujadas() === "vpd" && $('path[data-serie="clima/vpd"]'), "Estado abrió: " + dibujadas());
      assert(JSON.stringify(leerPreferencias(room).ultima) === ultima, "el acceso desde Estado pisó la elección");
      await abrir("estado");
      await abrir("graficos");
      await until(() => $("svg.grafico-u"), "el gráfico al volver por el menú");
      assert(dibujadas() === "temp,vpd", "el acceso desde Estado dejó cambiado el gráfico habitual");
    }, "estado");
  });

  await test("gráficos: Qué ver conserva los chips y el resumen queda en Análisis del rango", async () => {
    await conGraficosUxC((p) => {
      const r = completa(p);
      r.body.selection_stats = Object.fromEntries(Object.entries({temp: [24, 22, 26], rh: [55, 50, 60], vpd: [1.3, 1.1, 1.5]})
        .map(([v, [avg, min, max]]) => ["clima/" + v, {avg, min, max, n: 360, coverage_s: p.to - p.from}]));
      return r;
    }, async () => {
      const analisis = await until(() => $("[data-history-analysis] [data-selection-key]"), "el resumen de la señal");
      const selector = $("[data-history-selector]");
      assert(selector && $("button.chip-u", selector), "faltan los chips en Qué ver");
      assert(/promedio/i.test(analisis.textContent), "falta el promedio en Análisis del rango");
      assert(!/promedio|mín\.|máx\./i.test(selector.textContent), "Qué ver repite los promedios y extremos");
    });
  });

  await test("gráficos: ambos bordes de la banda contrastan 3:1 sobre día y noche en ambos temas", async () => {
    const temaAntes = document.documentElement.getAttribute("data-theme");
    try {
      await conGraficosUxC((p) => {
        const r = completa(p);
        const inicio = ((Math.floor(p.from / 60) % 1440) + 1440) % 1440;
        const hhmm = [Math.floor(inicio / 60), inicio % 60].map((n) => String(n).padStart(2, "0")).join(":");
        r.body.contexts = [{at: p.from, utc_offset_s: 0,
          phase: {...FASES[0], lights_on: hhmm, light_minutes: 180}, controllers: [CTRL("vpd-1", "vpd")]}];
        return r;
      }, async () => {
        if (!elegido(chipSenal("clima/vpd"))) await clic(chipSenal("clima/vpd"));
        const g = await until(() => $(".franja[data-variable=vpd] .gu-histeresis-borde")?.parentElement, "el VPD con banda");
        const bordes = $$(".gu-histeresis-borde", g);
        const fondos = [".fondo-ciclo-dia", ".fondo-ciclo-noche"].map((s) => $(s, g));
        assert(bordes.length >= 2 && fondos.every(Boolean), "faltan ambos bordes o los fondos de día y noche");
        for (const tema of ["light", "dark"]) {
          document.documentElement.setAttribute("data-theme", tema);
          for (const borde of bordes) {
            const {stroke, strokeOpacity} = getComputedStyle(borde);
            for (const fondo of fondos) {
              const contraste = contrasteBandaGrafico(stroke, getComputedStyle(fondo).fill, Number(strokeOpacity));
              assert(contraste >= 3, tema + " / " + fondo.getAttribute("class") + ": " + contraste.toFixed(2) + ":1");
            }
          }
        }
      });
    } finally {
      if (temaAntes === null) document.documentElement.removeAttribute("data-theme");
      else document.documentElement.setAttribute("data-theme", temaAntes);
    }
  });

  await test("gráficos: la válvula con estado desconocido muestra Registro parcial", async () => {
    const key = "potencia/co2";
    await conGraficosUxC((p) => {
      const r = completa(p);
      r.body.events = [[p.from + 120, key, "off", "", "observed", false]];
      return r;
    }, async () => {
      await elegirEventos([key]);
      const tramo = await until(() => $(".tramo[data-desconocido]", carril(key)), "el tramo sin observación");
      const total = $(".gu-total", tramo.closest(".carril-u"));
      assert(total.textContent === "Registro parcial", "el total del carril dice «" + total.textContent + "»");
    });
  });
