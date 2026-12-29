  // Gráficos dice por qué está vacío (sin sensores, juntando muestras, rango vacío,
  // historial sin destino o error al leerlo) y, con dos equipos de temperatura y humedad, abre una comparación con una
  // línea por fuente desde Estado y desde la tarjeta del equipo. La comparación no pisa la selección guardada.
  const p13Clima = (id, punto) => ({id, label: id === "clima-a" ? "Clima canopia" : "Clima entrada", status: "confirmed", room: "Sala", driver: "esphome", kind: "clima",
    host: "127.0.0.1", port: 9310, seen: [], settings: [], silent: false, alive: true,
    links: [{entity: "sensor/T", key: id + "/" + punto + "/temp", role: ""}, {entity: "sensor/H", key: id + "/" + punto + "/rh", role: ""}]});
  const p13Dos = {devices: [p13Clima("clima-a", "sht3x_44"), p13Clima("clima-b", "sht3x_45")]};
  const p13Sensores = (valor = 24) => ["clima-a/sht3x_44", "clima-b/sht3x_45"].flatMap((p, i) =>
    [{key: p + "/temp", value: valor === null ? null : valor + i, age_s: 3}, {key: p + "/rh", value: valor === null ? null : 60 + i, age_s: 3}]);
  // Gráficos con /state, /devices, /data y /history a medida. historia(json) devuelve el cuerpo o un número de estado HTTP.
  const p13Graficos = async ({mod, data = (j) => j, historia = (j) => j, devices = p13Dos, hash = "graficos"}, fn) => {
    const f0 = window.fetch;
    // El índice de /data lista las claves con historia: son las de este test, no las del arnés por defecto.
    let claves = [];
    window.fetch = async (u, o) => {
      const ruta = String(u).split("/cp/api/")[1] || "";
      if (o?.method || !/^(data|history)\b/.test(ruta)) return f0(u, o);
      const r = await f0(u, o), j = await r.json();
      const cuerpo = ruta.startsWith("data") ? data({...j, keys: claves}) : historia(j);
      return typeof cuerpo === "number" ? new Response(JSON.stringify({error: "historial caído"}), {status: cuerpo}) : new Response(JSON.stringify(cuerpo), {status: 200});
    };
    graficosApp.sesion.catalogo = null;
    // La selección del arnés (otros puntos) no entra: abre con temperatura y humedad del primer Clima.
    const conSeleccion = (fx) => {
      mod(fx);
      claves = fx.sensors.map((s) => s.key);
      graficosApp.sesion.cuarto = fx.room || "cuarto";
      graficosApp.sesion.seleccion = {puntos: ["clima-a/sht3x_44"], keys: ["clima-a/sht3x_44/temp", "clima-a/sht3x_44/rh"], eventos: [], proyectada: null};
    };
    try { await conEstado(conSeleccion, fn, hash, {devices}); } finally { window.fetch = f0; }
  };
  const p13Vacio = (j) => ({...j, series: {}, events: []});
  const p13Causa = () => until(() => $("[data-history-empty]:not([hidden])"), "el motivo del gráfico vacío");

  await test("sin sensores ni salidas Gráficos lo dice y lleva a conectar un Clima, en vez de pedir que elija", () =>
    p13Graficos({mod: (fx) => { fx.sensors = []; fx.outputs = []; }, data: (j) => ({...j, keys: [], catalog: []}), historia: p13Vacio, devices: {devices: []}}, async () => {
      const causa = await p13Causa();
      assert(causa.dataset.historyEmpty === "sin-sensores", "no distingue la falta de sensores: " + causa.dataset.historyEmpty + " · " + causa.textContent);
      assert(!/Elegí al menos/.test($("#app").textContent), "pide elegir aunque no hay qué elegir");
      assert($("a", causa)?.getAttribute("href") === "#dispositivos?alta=clima", "no lleva a conectar un Clima");
    }));

  // bucket_s es el balde de dibujo (rango/360), no cada cuánto guarda el historial (60 s): con un
  // rango largo no se lo presenta como la cadencia de guardado.
  await test("con lectura pero sin historial todavía dice que junta muestras, sin dar el balde de dibujo por cadencia", () =>
    p13Graficos({mod: (fx) => { fx.sensors = p13Sensores(); }, historia: (j) => ({...p13Vacio(j), bucket_s: 1680})}, async () => {
      const causa = await p13Causa();
      assert(causa.dataset.historyEmpty === "juntando" && /Juntando muestras/.test(causa.textContent),
        "no dice que está juntando muestras: " + causa.dataset.historyEmpty + " · " + causa.textContent);
      // El master publica la cadencia (sample_s) y el aviso la vuelve a decir; lo que no puede es tomar el balde.
      assert(!/cada 28 min/.test(causa.textContent), "presenta el balde de dibujo como cadencia del historial: " + causa.textContent);
    }));

  await test("sin datos en el rango, con el historial sin destino o con error al leerlo, cada caso dice el suyo", async () => {
    await p13Graficos({mod: (fx) => { fx.sensors = p13Sensores(null); }, historia: p13Vacio}, async () => {
      const causa = await p13Causa();
      assert(causa.dataset.historyEmpty === "rango" && /Sin datos/.test(causa.textContent), "no dice que el rango está vacío: " + causa.dataset.historyEmpty + " · " + causa.textContent);
    });
    await p13Graficos({mod: (fx) => { fx.sensors = p13Sensores(null); fx.storage = {kind: "sd", ok: false, last_error: "sin tarjeta"}; }, historia: p13Vacio}, async () => {
      const causa = await p13Causa();
      assert(causa.dataset.historyEmpty === "destino" && /No se pudo guardar el historial/.test(causa.textContent) && /sin tarjeta/.test(causa.textContent),
        "no dice que el historial no tiene dónde guardarse: " + causa.dataset.historyEmpty + " · " + causa.textContent);
    });
    await p13Graficos({mod: (fx) => { fx.sensors = p13Sensores(); }, historia: () => 500}, async () => {
      const causa = await p13Causa();
      assert(causa.dataset.historyEmpty === "error" && /No se pudo leer el historial/.test(causa.textContent), "no distingue el error al leer: " + causa.dataset.historyEmpty + " · " + causa.textContent);
    });
  });

  await test("con dos Clima, «Comparar» abre temperatura y humedad de los dos con su nombre, sin pisar la selección guardada", async () => {
    const conSeries = (j) => {
      const series = {...(j.series || {})};
      for (const x of p13Sensores()) series[x.key] = [[j.to - 600, x.value], [j.to - 300, x.value + 0.2]];
      return {...j, series};
    };
    await p13Graficos({mod: (fx) => { fx.sensors = p13Sensores(); }, historia: conSeries}, async () => {
      await until(() => $("svg.grafico-u"), "el gráfico");
    });
    const guardada = JSON.stringify(graficosApp.sesion.seleccion);
    await p13Graficos({mod: (fx) => { fx.sensors = p13Sensores(); }, historia: conSeries, hash: "graficos?comparar"}, async () => {
      await until(() => $("svg.grafico-u"), "el gráfico de la comparación");
      // El rótulo del selector sólo cuenta señales y equipos: los nombres de las dos fuentes van en sus chips.
      const rotulo = $$("[data-senal]").map((c) => c.textContent).join(" · ");
      assert(/canopia/i.test(rotulo) && /entrada/i.test(rotulo), "la comparación no nombra las dos fuentes en sus chips: " + rotulo);
      const senales = $$('[data-senal][aria-pressed="true"]').map((c) => c.dataset.senal).sort();
      assert(["clima-a/sht3x_44/rh", "clima-a/sht3x_44/temp", "clima-b/sht3x_45/rh", "clima-b/sht3x_45/temp"].every((k) => senales.includes(k)),
        "no elige temperatura y humedad de los dos: " + senales.join(", "));
    });
    assert(JSON.stringify(graficosApp.sesion.seleccion) === guardada, "la comparación pisó la selección guardada");
  });

  await test("Estado y la tarjeta del Clima llevan a la comparación cuando hay dos fuentes", async () => {
    await conEstado((fx) => { fx.sensors = p13Sensores(); }, async () => {
      const ir = await until(() => $("[data-comparar-puntos] a, a[data-comparar-puntos]"), "el acceso a comparar en Estado");
      assert(ir.getAttribute("href") === "#graficos?comparar", "Estado no lleva a la comparación: " + ir.getAttribute("href"));
    }, "estado", {devices: p13Dos});
    await conEstado((fx) => { fx.sensors = p13Sensores(); }, async () => {
      const ir = await until(() => $('[data-device-id="clima-a"] [data-comparar-puntos] a'), "el acceso a comparar en la tarjeta del Clima");
      assert(ir.getAttribute("href") === "#graficos?comparar", "la tarjeta no lleva a la comparación");
    }, "dispositivos", {devices: p13Dos});
    await conEstado((fx) => { fx.sensors = p13Sensores().slice(0, 2); }, async () => {
      await until(() => $(".metric"), "las mediciones");
      assert(!$("[data-comparar-puntos]"), "ofrece comparar con una sola fuente");
    }, "estado", {devices: {devices: [p13Dos.devices[0]]}});
  });

  // En Comparar, una fuente con historial y otra nueva que todavía no guardó nada: se dice cuál junta.
  await test("comparando, la fuente nueva sin historial dice que junta muestras aunque la otra tenga", () =>
    p13Graficos({mod: (fx) => { fx.sensors = p13Sensores(); }, hash: "graficos?comparar", historia: (j) => {
      const series = {...(j.series || {})};
      for (const x of p13Sensores().slice(0, 2)) series[x.key] = [[j.to - 600, x.value], [j.to - 300, x.value + 0.2]];
      return {...j, series};
    }}, async () => {
      await until(() => $("svg.grafico-u"), "el gráfico de la comparación");
      const causa = await p13Causa();
      assert(causa.dataset.historyEmpty === "juntando" && /entrada/i.test(causa.textContent) && !/canopia/i.test(causa.textContent),
        "no dice que la fuente nueva está juntando muestras: " + causa.dataset.historyEmpty + " · " + causa.textContent);
    }));

  // Comparar pasa por el tope de puntos del gráfico (4): con 5 Clima quedan 4 y lo dice.
  await test("con más fuentes que el tope, Comparar abre las primeras y dice cuántas quedaron afuera", async () => {
    const ids = ["clima-a", "clima-b", "clima-c", "clima-d", "clima-e"];
    const cinco = {devices: ids.map((id) => p13Clima(id, "sht3x_44"))};
    const sensores = ids.flatMap((id, i) => [{key: id + "/sht3x_44/temp", value: 24 + i, age_s: 3}, {key: id + "/sht3x_44/rh", value: 60 + i, age_s: 3}]);
    await p13Graficos({mod: (fx) => { fx.sensors = sensores; }, devices: cinco, hash: "graficos?comparar", historia: (j) => {
      const series = {...(j.series || {})};
      for (const x of sensores) series[x.key] = [[j.to - 600, x.value], [j.to - 300, x.value + 0.2]];
      return {...j, series};
    }}, async () => {
      await until(() => $("svg.grafico-u"), "el gráfico de la comparación");
      const senales = $$('[data-senal][aria-pressed="true"]').map((c) => c.dataset.senal);
      assert(senales.length === 8, "no respeta el tope de 4 fuentes: " + senales.join(", "));
      const tope = $("[data-comparar-tope]");
      assert(tope && visible(tope) && /4 de 5/.test(tope.textContent), "no dice que quedaron fuentes afuera: " + (tope?.textContent || "sin aviso"));
    });
  });
