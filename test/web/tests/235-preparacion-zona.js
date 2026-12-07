  // La preparación por zona sale de lo que publica el master (zones, pump y pressure_switch) y
  // una sola función la pinta igual en Hoy, Programas e Instalación. El master la publica en
  // GET /irrigation/zones, ya no en /state; el fixture la sirve por esa ruta.
  const c235Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();
  await test("riego preparación: la zona dice lo mismo en Hoy, Programas e Instalación", () => conRiego(async (fx) => {
    fx.data.state.irrigation = {...fx.data.state.irrigation, running: false, queue: [], test: null};
    fx.data["irrigation/zones"] = {pump: "riego/bomba", pressure_switch: false,
      zones: [{zone: 1, valve: "riego/zona1", device: "riego", max_s: 30, flow_ml_min: 0, missing: [], ready: true},
        {zone: 2, valve: "riego/zona2", device: "riego", max_s: null, flow_ml_min: 12.5, missing: ["max_unknown"], ready: false}]};
    await abrir("riego", true);
    const card = await until(() => $('[data-riego="ahora"]'), "la tarjeta de riego");
    const zona = $("[data-zona-riego]", card);
    zona.value = "2";
    zona.dispatchEvent(new Event("input"));
    zona.dispatchEvent(new Event("change"));
    const hoy = c235Texto(await until(() => $('[data-riego="ahora"] [data-preparacion-zona="2"]'), "la preparación en Hoy"));
    assert(hoy.startsWith("Falta que el equipo informe el máximo."), "hoy: " + hoy);
    assert(hoy.includes("Máximo: sin dato") && hoy.includes("Caudal: 12,5 ml/min") && hoy.includes("Bomba: "), "hoy: " + hoy);
    await abrir("riego-config", true);
    const programas = c235Texto(await until(() => $('[data-zona="2"] [data-preparacion-zona="2"]'), "la preparación en Programas"));
    await abrir("riego-config/instalacion", true);
    const instalacion = c235Texto(await until(() => $('[data-zona="2"] [data-preparacion-zona="2"]'), "la preparación en Instalación"));
    assert(programas === hoy && instalacion === hoy, "distinto: hoy «" + hoy + "», programas «" + programas + "», instalación «" + instalacion + "»");
    assert(c235Texto($('[data-zona="1"] [data-prep-estado]')) === "Lista para regar.", "zona 1: " + c235Texto($('[data-zona="1"] [data-preparacion-zona]')));
  }));
