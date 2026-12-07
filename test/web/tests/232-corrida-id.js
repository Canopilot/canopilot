  // La corrida nueva se reconoce por su id (irrigation.today[].id), también cuando el cambio
  // de día vació el diario y quedan menos corridas que al pedir. Contarlas la dejaba en «Arrancando» hasta el plazo.
  await test("riego ahora: tras el cambio de día, la corrida nueva por id no queda en Arrancando", () => conRiego(async (fx) => {
    pedidoRiego = null;
    const c232 = (id, at) => ({id, zone: 1, at, s: 60, ml: null, effective_s: 60, effective_ml: null, estimated: true, interrupted: false, origin: "manual", completed: true});
    fx.data.devices.devices[0].settings = [zonaMax(120)];
    fx.data.state.irrigation = {...fx.data.state.irrigation, running: false, queue: [], test: null, confirmed: true, today: [c232(7, "22:00"), c232(8, "23:00")], next: []};
    fx.interceptar = async (path) => {
      if (path !== "irrigate") return null;
      fx.data.state.irrigation.today = [c232(9, "00:00")];
      return fx.json({ok: true});
    };
    await abrir("riego", true);
    const card = await until(() => $('[data-riego="ahora"]'), "la tarjeta de riego");
    const zona = $("[data-zona-riego]", card);
    zona.value = "1";
    zona.dispatchEvent(new Event("input"));
    zona.dispatchEvent(new Event("change"));
    // La cantidad y la unidad se conservan entre redibujos (y entre tests): se fijan acá para no heredar, p. ej.,
    // los «3 min» de 03-riego, que superan el máximo de la zona y dejan Regar deshabilitado.
    {const u = $$("select", card).find((x) => [...x.options].some((o) => o.value === "ml")); u.value = "min"; u.dispatchEvent(new Event("input")); u.dispatchEvent(new Event("change"));}
    await escribir(campo(card, "Cantidad"), 1);
    const regar = await until(() => { const b = $("button.regar-ya", card); return b && !b.disabled && b; }, "Regar habilitado");
    const desde = Date.now();
    regar.click();
    await until(() => $('[data-riego="ahora"] [data-ultimo-riego]')?.textContent.includes("00:00") && $('[data-riego="ahora"] [data-chip-riego]').textContent === "Detenido" && true, "la corrida nueva", 2500);
    assert(Date.now() - desde < 2500, "tardó el plazo del pedido");
  }));
