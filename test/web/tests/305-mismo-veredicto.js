// La misma lectura da el mismo veredicto y el mismo color en Estado y en Control › Ambiente, salvo «Mezclando», que en Control va sin color. Se juzga el promedio que usa el control; el número que se ve es la lectura.
{
  const fases = {active: "prueba", today: {name: "prueba", day: {}, night: {}}, phases: [{name: "prueba", day: {}, night: {}}]};
  const casos = [
    {caso: "VPD que se lee 1,4 con banda 1,2 a 1,4", variable: "vpd", band: 0.2, target: 1.3, value: 1.36, reading: 1.404, why: "demand", clase: "ok", texto: "En objetivo"},
    {caso: "VPD pasado con el promedio adentro", variable: "vpd", band: 0.2, target: 1.3, value: 1.36, reading: 1.42, why: "in_band", clase: "ok", texto: "En objetivo"},
    {caso: "VPD adentro con el promedio afuera", variable: "vpd", band: 0.2, target: 1.3, value: 1.45, reading: 1.35, why: "demand", clase: "warn", texto: "En promedio, 0,15 kPa sobre el objetivo"},
    {caso: "VPD muy lejos", variable: "vpd", band: 0.2, target: 1.3, value: 1.7, reading: 1.72, why: "demand", clase: "bad", texto: "0,42 kPa sobre el objetivo"},
    {caso: "CO₂ pasado", variable: "co2", band: 100, target: 1200, value: 1274, why: "out_of_band", clase: "warn", texto: "74 ppm sobre el objetivo"},
    {caso: "CO₂ bajo mientras mezcla", variable: "co2", band: 100, target: 1200, value: 1100, why: "co2_wait", clase: "warn", claseControl: "neutral", control: "Mezclando"},
    {caso: "CO₂ con las luces apagadas", variable: "co2", band: 100, target: 1200, value: 700, why: "co2_lights_off", luz: "off", clase: "neutral", control: "Pausado sin luz"},
    {caso: "temperatura a 0,8 °C con banda de 1 °C", variable: "temp", band: 1, target: 24, value: 24.8, why: "demand", clase: "ok", texto: "En objetivo"},
    {caso: "humedad sin lectura", variable: "rh", band: 6, target: 60, value: null, why: "no_data", clase: "warn", texto: "Sin lectura"}
  ];
  for (const c of casos) await test("mismo veredicto en Estado y en Control: " + c.caso, async () => {
    const mod = (fx) => {
      fx.phase = "prueba"; fx.light = {...(fx.light || {}), state: c.luz || "on"}; fx.leaf_offset_now = 0; fx.shortcut = {active: false};
      fx.sensors = ["temp", "rh", "vpd", "co2"].filter((v) => c.value !== null || v !== c.variable).map((v) => ({key: "clima/" + v, age_s: 1,
        value: v === c.variable ? c.reading ?? c.value : {temp: 24, rh: 60, vpd: 1.2, co2: 900}[v]}));
      fx.controllers = [{id: "amb", variable: c.variable, active: true, why: c.why, no_data: c.why === "no_data", value: c.value, target: c.target,
        ...(c.reading === undefined ? {} : {reading: c.reading})}];
    };
    const override = {phases: fases, controllers: {controllers: [{id: "amb", name: "Prueba", variable: c.variable, enabled: true, band: c.band,
      source: {op: "single", points: ["clima"]}, targets: [{phase: "prueba", day: c.target, night: c.target}], outputs: [], pulse_s: 5, wait_s: 120}]}};
    const plano = (el) => (el?.textContent || "").replace(/\u00a0/g, " ");
    let estado, control;
    await conEstado(mod, async () => {
      const m = await until(() => $(".metric." + c.variable), "la tarjeta en Estado"), valor = $(".big .valor", m);
      estado = {clase: m.dataset.estado, texto: plano($(".estado-metrica", m)), numero: plano(valor), color: valor && getComputedStyle(valor).color};
    }, "estado", override);
    await conEstado(mod, async () => {
      const t = await until(() => $('[data-control="amb"]'), "la tarjeta en Control"), chip = $(".estado-control", t);
      const tono = (nombre) => { const p = h("i", {style: "color:var(--" + nombre + ")"}); t.append(p); const x = getComputedStyle(p).color; p.remove(); return x; };
      const color = getComputedStyle(chip).color, punto = getComputedStyle(chip, "::before").backgroundColor;
      control = {clase: [["ok", "ok"], ["warn", "warn"], ["bad", "danger"]].find(([, x]) => color === tono(x))?.[0] || "neutral", texto: plano(chip), numero: plano($(".control-ahora", t)), color, punto};
    }, "controladores", override);
    assert(estado.clase === c.clase, "Estado: " + JSON.stringify(estado));
    assert(control.clase === (c.claseControl || estado.clase), "Control " + JSON.stringify(control) + " y Estado " + JSON.stringify(estado));
    if (c.texto) assert(estado.texto === c.texto && control.texto === c.texto, "palabras distintas: Estado «" + estado.texto + "», Control «" + control.texto + "»");
    if (c.control) assert(control.texto === c.control, "Control no nombra la pausa: " + control.texto);
    if (c.value !== null) assert(estado.numero && control.numero.endsWith(estado.numero), "números distintos: «" + estado.numero + "» y «" + control.numero + "»");
    if (c.clase !== "neutral" && !c.claseControl && estado.color) assert(control.color === estado.color && control.punto === estado.color, "colores distintos: " + estado.color + ", " + control.color + " y el punto " + control.punto);
  });

  await test("ambiente: dos etapas sobre el mismo sensor, cada una con su salida, no se pisan ni dan dos colores", async () => {
    const etapa = (id, salida, day) => ({id, name: id, variable: "vpd", enabled: true, band: 0.2, source: {op: "single", points: ["clima"]},
      targets: [{phase: "prueba", day, night: day}], outputs: [{role: "deshumidificador", direction: "raises", keys: ["pot/" + salida]}], pulse_s: 5, wait_s: 120});
    const vivo = (id, salida, target) => ({id, variable: "vpd", active: true, why: "out_of_band", no_data: false, value: 1.36, target, takes: {deshumidificador: ["pot/" + salida]}});
    const equipo = {id: "pot", label: "Potencia", status: "confirmed", room: "Sala", driver: "esphome", kind: "potencia", host: "127.0.0.1", port: 9312, settings: [], silent: false, alive: true,
      seen: ["switch/A", "switch/B"], links: ["a", "b"].map((x) => ({entity: "switch/" + x.toUpperCase(), key: "pot/" + x, role: "deshumidificador", label: "Deshu " + x.toUpperCase()}))};
    await conEstado((fx) => {
      fx.phase = "prueba"; fx.light = {...(fx.light || {}), state: "on"};
      fx.sensors = [{key: "clima/temp", value: 27, age_s: 1}, {key: "clima/rh", value: 62, age_s: 1}, {key: "clima/vpd", value: 1.36, age_s: 1}];
      fx.controllers = [vivo("uno", "a", 1.3), vivo("dos", "b", 0.5)];
      fx.outputs = ["a", "b"].map((x) => ({key: "pot/" + x, on: false, observed: false, manual: false, owner: "", cause: ""}));
    }, async () => {
      const de = (id, q) => $(`[data-control="${id}"] ${q}`), clases = (id) => ["ok", "warn", "bad"].filter((x) => de(id, ".estado-control").classList.contains(x)).join();
      await until(() => de("dos", ".estado-control"), "las dos etapas");
      assert(clases("uno") === "ok" && clases("dos") === "", "colores: «" + clases("uno") + "» y «" + clases("dos") + "»");
      assert(/^0,86.kPa sobre el objetivo$/.test(de("dos", ".estado-control").textContent), "la etapa 2 no dice a cuánto está: " + de("dos", ".estado-control").textContent);
      for (const [id, propia, ajena] of [["uno", "Deshu A", "Deshu B"], ["dos", "Deshu B", "Deshu A"]]) {
        const maneja = de(id, ".ambiente-toca").textContent;
        assert(maneja.includes(propia) && !maneja.includes(ajena), id + " maneja de más: " + maneja);
        assert(de(id, ".ambiente-aviso").hidden, id + " avisa una salida compartida que no comparte: " + de(id, ".ambiente-aviso").textContent);
      }
    }, "controladores", {phases: fases, devices: {devices: [equipo]}, controllers: {controllers: [etapa("uno", "a", 1.3), etapa("dos", "b", 0.5)]}});
  });
}
