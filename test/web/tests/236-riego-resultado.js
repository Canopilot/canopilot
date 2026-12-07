  // Una zona nueva nace de su válvula y la última corrida de hoy dice cómo terminó.
  await test("riego zonas: Agregar zona lleva a Configurar salidas y no crea una zona sin válvula", () => conPrograma([zonaPrograma(1)], async (fx) => {
    fx.data.devices.devices[0].links = fx.data.devices.devices[0].links.filter((l) => l.role !== "zona2");
    await abrir("riego-config", true);
    const c9Agregar = await until(() => $('[data-riego="zonas"] [data-agregar-zona]'), "Agregar zona");
    assert(c9Agregar.tagName === "A" && c9Agregar.getAttribute("href") === "#dispositivos/riego?configurar-salidas=riego",
      "Agregar zona no lleva a Configurar salidas del equipo de riego: " + c9Agregar.tagName + " " + c9Agregar.getAttribute("href"));
    assert(!filaZona(2), "apareció la zona 2 sin válvula");
  }));

  await test("riego ahora: detenido, dice cómo terminó la última corrida de hoy", () => conRiego(async (fx) => {
    const c9Corrida = {zone: 1, at: "10:00", s: 30, ml: null, effective_s: 30, effective_ml: null, estimated: true, interrupted: false, origin: "manual", completed: true};
    fx.data.state.irrigation = {...fx.data.state.irrigation, running: false, queue: [], test: null, confirmed: true, today: [c9Corrida], next: []};
    await abrir("riego", true);
    const c9Linea = await until(() => $('[data-riego="ahora"] [data-ultimo-riego]'), "la última corrida");
    assert(c9Linea.textContent === "Último: Zona 1 a las 10:00 · hecho", "fin confirmado: " + c9Linea.textContent);
    fx.data.state.irrigation.today = [{...c9Corrida, completed: false, interrupted: true, uncertain: true, effective_s: null, effective_max_s: 12}];
    await abrir("riego", true);
    assert($('[data-riego="ahora"] [data-ultimo-riego]')?.textContent === "Último: Zona 1 a las 10:00 · fin incierto", "fin incierto: " + $('[data-riego="ahora"] [data-ultimo-riego]')?.textContent);
    await abrir("estado", true);
    assert($(".irrigation [data-ultimo-riego]")?.textContent === "Último: Zona 1 a las 10:00 · fin incierto", "la portada no dice la última corrida: " + $(".irrigation")?.textContent);
  }));

  await test("riego ahora: un arranque que ya terminó no queda en Arrancando", () => conRiego(async (fx) => {
    pedidoRiego = null;
    fx.data.devices.devices[0].settings = [zonaMax(120)];
    fx.data.state.irrigation = {...fx.data.state.irrigation, running: false, queue: [], test: null, confirmed: true, today: [], next: []};
    fx.interceptar = async (path) => {
      if (path !== "irrigate") return null;
      fx.data.state.irrigation.today = [{zone: 1, at: "10:00", s: 60, ml: null, effective_s: 60, effective_ml: null, estimated: true, interrupted: false, origin: "manual", completed: true}];
      return fx.json({ok: true});
    };
    await abrir("riego", true);
    const c9Card = await until(() => $('[data-riego="ahora"]'), "la tarjeta de riego");
    const c9Zona = $("[data-zona-riego]", c9Card);
    c9Zona.value = "1";
    c9Zona.dispatchEvent(new Event("input"));
    c9Zona.dispatchEvent(new Event("change"));
    // La cantidad y la unidad se conservan entre redibujos (y entre tests): se fijan acá para no heredar, p. ej.,
    // los «3 min» de 03-riego, que superan el máximo de la zona y dejan Regar deshabilitado.
    {const u = $$("select", c9Card).find((x) => [...x.options].some((o) => o.value === "ml")); u.value = "min"; u.dispatchEvent(new Event("input")); u.dispatchEvent(new Event("change"));}
    await escribir(campo(c9Card, "Cantidad"), 1);
    const c9Regar = await until(() => { const b = $("button.regar-ya", c9Card); return b && !b.disabled && b; }, "Regar habilitado");
    const c9Desde = Date.now();
    c9Regar.click();
    await until(() => $('[data-riego="ahora"] [data-ultimo-riego]'), "el resultado de la corrida", 2500);
    assert(Date.now() - c9Desde < 2500, "tardó el plazo del pedido");
    assert($('[data-riego="ahora"] [data-chip-riego]').textContent === "Detenido", "chip: " + $('[data-riego="ahora"] [data-chip-riego]').textContent);
  }));
