  // Con la tarjeta de Hoy ya armada, el sondeo refresca la preparación de la zona y «Último:». La
  // preparación sale de GET /irrigation/zones.
  const f270Zonas = (max, missing) => ({pressure_switch: false, pump: "riego/bomba", zones: [
    {zone: 1, valve: "riego/zona1", device: "riego", max_s: 30, flow_ml_min: 0, missing: [], ready: true},
    {zone: 2, valve: "riego/zona2", device: "riego", max_s: max, flow_ml_min: 0, missing, ready: !missing.length}]});
  const f270Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();
  await test("riego hoy: el sondeo refresca la preparación de la zona y la última corrida", () => conRiego(async (fx) => {
    fx.data["irrigation/zones"] = f270Zonas(null, ["max_unknown"]);
    fx.data.state.irrigation = {...fx.data.state.irrigation, running: false, queue: [], test: null, confirmed: true, today: [], next: []};
    await abrir("riego", true);
    const card = await until(() => $('[data-riego="ahora"]'), "la tarjeta de riego");
    const zona = $("[data-zona-riego]", card);
    zona.value = "2";
    zona.dispatchEvent(new Event("input"));
    zona.dispatchEvent(new Event("change"));
    const estado = () => f270Texto($('[data-riego="ahora"] [data-preparacion-zona="2"] [data-prep-estado]'));
    await until(() => estado() === "Falta que el equipo informe el máximo.", "la zona 2 sin máximo");
    assert(!f270Texto($('[data-riego="ahora"] [data-ultimo-riego]')), "hay una última corrida antes de regar");
    fx.data["irrigation/zones"] = f270Zonas(90, []);
    fx.data.state.irrigation.today = [{zone: 1, at: "10:00", s: 30, ml: null, effective_s: 30, effective_ml: null, estimated: true,
      interrupted: false, origin: "programa", completed: true, id: 5}];
    await until(() => estado() === "Lista para regar.", "la preparación al día tras el sondeo", 5000);
    await until(() => f270Texto($('[data-riego="ahora"] [data-ultimo-riego]')) === "Último: Zona 1 a las 10:00 · hecho", "la última corrida tras el sondeo", 5000);
  }));

  await test("riego preparación: un equipo que no contesta no deja la zona lista", () => conRiego(async (fx) => {
    fx.data["irrigation/zones"] = {pressure_switch: false, pump: "riego/bomba", zones: [
      {zone: 1, valve: "riego/zona1", device: "riego", max_s: 30, flow_ml_min: 0, missing: ["device_silent"], ready: false}]};
    fx.data.state.irrigation = {...fx.data.state.irrigation, running: false, queue: [], test: null, confirmed: true, today: [], next: []};
    await abrir("riego-config", true);
    const prep = await until(() => $('[data-zona="1"] [data-preparacion-zona="1"]'), "la preparación de la zona 1");
    assert(f270Texto($("[data-prep-estado]", prep)) === "Falta que el equipo conteste.", "estado: " + f270Texto(prep));
  }));
