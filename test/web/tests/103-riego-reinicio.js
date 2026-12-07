  await test("riego reinicio: muestra interrupción y última etapa confirmada sin reanudar", () => conEstado((fx) => {
    fx.irrigation = {...fx.irrigation, running: false, stage: "idle", confirmed: true, queued: 0, queue: [],
      interrupted_boot: {zone: 1, stage: "valve_open"}};
  }, async () => {
    const aviso = await until(() => $('[data-riego="reinicio"]'), "aviso de reinicio");
    assert(aviso.textContent.includes("Interrumpido por reinicio"), "falta motivo: " + aviso.textContent);
    assert(/Zona 1/.test(aviso.textContent), "falta zona: " + aviso.textContent);
    assert(/Última etapa confirmada: válvula abierta/.test(aviso.textContent), "falta etapa confirmada: " + aviso.textContent);
    assert(!/Regando|Reanudar/.test(aviso.textContent), "el aviso presenta una corrida activa");
    assert(!$("button", aviso), "ofrece reanudar una corrida perdida");
  }, "riego"));

  await test("riego reinicio: ON sin reporte no se presenta como Regando", () => conEstado((fx) => {
    fx.irrigation = {...fx.irrigation, running: false, stage: "idle", confirmed: false,
      interrupted_boot: {zone: 2, stage: "unconfirmed"}};
  }, async () => {
    const aviso = await until(() => $('[data-riego="reinicio"]'), "aviso sin confirmación");
    assert(/Zona 2/.test(aviso.textContent) && /Sin etapa confirmada/.test(aviso.textContent), "inventó confirmación: " + aviso.textContent);
  }, "riego"));

  await test("riego reinicio: masters sin marca no muestran interrupción", () => conEstado((fx) => {
    delete fx.irrigation.interrupted_boot;
  }, async () => {
    await until(() => $('[data-riego="ahora"]'), "Riego");
    assert(!$('[data-riego="reinicio"]'), "inventó reinicio sin marca");
  }, "riego"));
