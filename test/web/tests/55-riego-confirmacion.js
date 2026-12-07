  await test("riego: Arrancando y Parar desde el pedido, stop espera ACK y Detenido espera confirmación", async () => {
    const ms0 = STATE_MS;
    STATE_MS = 60000;
    try {
      await conEstado((fx) => {
        fx.irrigation = {...fx.irrigation, running: false, confirmed: true, stopping: false, stage: "idle", queue: []};
      }, async (fx) => {
        const card = await until(() => $('[data-riego="ahora"]'), "Ahora");
        await escribir(campo(card, "Cantidad"), 1);
        const f0 = window.fetch, calls = [];
        let aceptar;
        window.fetch = (u, o) => {
          const path = String(u).split("/cp/api/")[1];
          if (o?.method === "POST" && path === "irrigate") {
            calls.push(path);
            return new Promise((resolve) => { aceptar = () => resolve(new Response('{"ok":true}')); });
          }
          if (o?.method === "POST" && path === "irrigate/stop") {
            calls.push(path);
            fx.irrigation = {...fx.irrigation, running: false, stopping: false, confirmed: true, stage: "idle"};
            return Promise.resolve(new Response('{"ok":true}'));
          }
          return f0(u, o);
        };
        try {
          const regar = $("button.regar-ya", card);
          assert(regar && !regar.disabled, "Regar bloqueado");
          regar.click();
          assert($("[data-chip-riego]", card).textContent === "Arrancando", "no mostró Arrancando desde el pedido");
          const parar = $("[data-parar-riego]", card);
          assert(parar && !parar.hidden && !parar.disabled, "Parar no disponible durante el pedido");
          parar.click();
          assert($("[data-chip-riego]", card).textContent === "Parando", "no mostró Parando desde el pedido");
          assert(calls.join() === "irrigate", "stop se adelantó al arranque: " + calls);
          aceptar();
          await until(() => calls.length === 2 && $("[data-chip-riego]").textContent === "Detenido", "stop detrás de ACK y estado confirmado");
          assert(!$$(".toast").some((t) => t.textContent === "Riego detenido"), "toast adelantó confirmación");
        } finally { window.fetch = f0; }
      }, "riego", {devices: {devices: [{id: "riego", status: "ok", settings: [{name: "Zona max abierta", value: 7200}], links: [{key: "riego/zona1", role: "zona1", entity: "switch/Zona 1"}]}]}});
    } finally { STATE_MS = ms0; }
  });

  await test("riego: Parar después del ACK de un pedido en cola cancela la cola", async () => {
    const ms0 = STATE_MS;
    STATE_MS = 60000;
    try {
      await conEstado((fx) => {
        fx.irrigation = {...fx.irrigation, running: false, confirmed: true, stopping: false, stage: "idle", queue: []};
      }, async () => {
        const card = await until(() => $('[data-riego="ahora"]'), "Ahora");
        const f0 = window.fetch, calls = [];
        let aceptar;
        window.fetch = (u, o) => {
          const path = String(u).split("/cp/api/")[1];
          if (o?.method === "POST" && path === "irrigate") {
            calls.push(path);
            return new Promise((resolve) => {
              aceptar = () => resolve(new Response('{"ok":true,"queued":true}'));
            });
          }
          if (o?.method === "POST" && path === "irrigate/stop") {
            calls.push(path);
            return Promise.resolve(new Response('{"ok":true}'));
          }
          return f0(u, o);
        };
        try {
          await escribir(campo(card, "Cantidad"), 1);
          $("button.regar-ya", card).click();
          const parar = $("[data-parar-riego]", card);
          assert(parar && !parar.hidden && !parar.disabled, "Parar no disponible durante el pedido");
          parar.click();
          assert(calls.join() === "irrigate", "stop se adelantó al ACK: " + calls);
          aceptar();
          await until(() => calls.length === 2, "stop después del ACK en cola");
          assert(calls.join() === "irrigate,irrigate/stop", "stop no canceló el pedido en cola: " + calls);
        } finally { window.fetch = f0; }
      }, "riego", {devices: {devices: [{id: "riego", status: "ok", settings: [{name: "Zona max abierta", value: 7200}], links: [{key: "riego/zona1", role: "zona1", entity: "switch/Zona 1"}]}]}});
    } finally { STATE_MS = ms0; }
  });
  await test("riego Hoy: Interrumpido distingue pedido y efectivo y total estimado", () => conEstado((fx) => {
    fx.irrigation = {...fx.irrigation, running: false, confirmed: true, today_zones: [], next: [], today: [
      {zone: 1, at: "10:00", s: 60, effective_s: 60, effective_ml: null, estimated: true, completed: true, origin: "manual"},
      {zone: 1, at: "10:02", s: 60, effective_s: 7, effective_ml: null, estimated: true, interrupted: true, origin: "manual"}
    ]};
  }, async () => {
    const hoy = await until(() => $('[data-hoy-zona="1"]'), "Hoy");
    assert(/total estimado 67/.test(hoy.textContent), "sumó pedido: " + hoy.textContent);
    assert(/Interrumpido/.test(hoy.textContent), "no distinguió interrupción");
    assert(/pedido 60.*efectivo 7/s.test(hoy.textContent), "faltan pedido y efectivo: " + hoy.textContent);
  }, "riego"));

  await test("riego: rechazo limpia el pedido, error incierto lo mantiene y sin dato efectivo no suma pedido", async () => {
    const api0 = api, txt = (ir) => chipRiego(ir, []).textContent;
    try {
      api = () => Promise.reject(new Error("rechazado"));
      await enviarRiegoConfirmado("irrigate", {zone: 1, seconds: 60}, async () => {}, "pedido");
      assert(txt({running: false, confirmed: true}) === "Detenido", "un rechazo dejó el pedido: " + txt({running: false, confirmed: true}));
      api = () => Promise.reject(Object.assign(new Error("incierto"), {uncertain: true}));
      await enviarRiegoConfirmado("irrigate", {zone: 1, seconds: 60}, async () => {}, "pedido");
      assert(txt({running: false, confirmed: true}) === "Arrancando", "un error incierto soltó el pedido");
      reconciliarPedidoRiego({running: true, confirmed: true});
      assert(txt({running: true, stage: "pumping", confirmed: true}) === "Regando", "no pasó a Regando con estado confirmado");
      assert(txt({running: true, stage: "pumping", confirmed: false}) === "Arrancando", "Regando sin confirmar");
    } finally { api = api0; pedidoRiego = null; }
    const sin = tarjetaHoy({irrigation: {today: [{zone: 1, at: "10:00", s: 60, effective_s: null, effective_ml: null, interrupted: true, estimated: true}], next: []}}).textContent;
    assert(/sin dato efectivo/.test(sin) && !/total[^·]*60/.test(sin), "sumó lo pedido: " + sin);
  });
