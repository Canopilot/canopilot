// La humedad llevada por VPD: sin control propio de HR, la tarjeta de HR no se juzga contra un objetivo propio.
await test("estado: sin control de HR y con VPD, la HR se juzga contra su ≈ del VPD, calculado con la temperatura de ahora", async () => {
  const fases = JSON.parse(JSON.stringify(await get("phases")));
  await conEstado((s) => {
    s.light = {...(s.light || {}), state: "on"};
    s.leaf_offset_now = 0;
    const fase = fases.phases.find((p) => p.name === s.phase) || fases.phases[0];
    s.phase = fase.name;
    // derived_rh viene del master con la temperatura OBJETIVO de la fase; 99 delata si la web lo usa tal cual.
    fase.day = {...fase.day, temp: 30, vpd: 1.1, derived_rh: 99};
    delete fase.day.rh;
    fases.today = {name: fase.name, day: fase.day, night: fase.night};
    const fijar = (key, value) => {
      const x = (s.sensors || []).find((y) => y.key === key);
      if (x) Object.assign(x, {value, age_s: 5}); else s.sensors = [...(s.sensors || []), {key, value, age_s: 5}];
    };
    fijar("clima/temp", 25);
    // la tarjeta de HR habla de humedad: se compara con la HR que pide el VPD (≈ 65 % a 25 °C).
    fijar("clima/rh", 65);
    s.controllers = [...(s.controllers || []).filter((c) => c.variable !== "vpd" && c.variable !== "rh" && c.variable !== "temp"),
      {id: "vpd-prueba", variable: "vpd", value: 1.12, target: 1.1, band: 0.2, why: "in_band", members: {used: 1, expected: 1}}];
  }, async () => {
    const rh = await until(() => $(".metric.rh"), "la tarjeta de HR");
    const vpd = $(".metric.vpd");
    assert(vpd.dataset.estado === "ok", "el VPD en banda no está en verde: " + vpd.dataset.estado);
    assert(rh.dataset.estado === "ok" && !$(".estado-metrica", rh), "la HR no refleja la banda derivada o agregó un chip: " + rh.dataset.estado);
    // (svp(25) − 1,1) / svp(25) = 65 %, con la lectura de 25 °C y no con los 30 °C del objetivo.
    // El color sale contra ese %, así que se ve como objetivo; el pie aclara que no es propio.
    assert(/sigue al VPD/.test(rh.textContent) && /Objetivo de día 65(,\d)?\s*%/.test($("[data-objetivo]", rh)?.textContent) && !/≈/.test(rh.textContent), "la HR que sigue al VPD no muestra su % equivalente: " + rh.textContent);
    const orden = $$(".metrics > .metric").map((m) => ["temp", "rh", "vpd", "co2"].find((v) => m.classList.contains(v)));
    assert(orden.slice(0, 3).join() === "temp,rh,vpd", "el orden de las tarjetas cambió: " + orden.join());
  }, "estado", {phases: fases});
});
