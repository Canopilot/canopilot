  // Una corrida cortada por «Parar» es una detención; cortada por otra cosa, interrumpida.
  // Lo dice el master por corrida (irrigation.today[].stopped).
  await test("riego: la última corrida dice detenido si la paró alguien e interrumpido si no", () => conRiego(async (fx) => {
    const c231 = {zone: 1, at: "10:00", s: 30, ml: null, effective_s: 5, effective_ml: null, estimated: true, interrupted: true, origin: "manual", completed: false};
    fx.data.state.irrigation = {...fx.data.state.irrigation, running: false, queue: [], test: null, confirmed: true, today: [{...c231, stopped: true}], next: []};
    await abrir("riego", true);
    const linea = await until(() => $('[data-riego="ahora"] [data-ultimo-riego]'), "la última corrida");
    assert(linea.textContent === "Último: Zona 1 a las 10:00 · detenido", "con Parar: " + linea.textContent);
    fx.data.state.irrigation.today = [{...c231, stopped: false}];
    await abrir("riego", true);
    const otra = $('[data-riego="ahora"] [data-ultimo-riego]')?.textContent;
    assert(otra === "Último: Zona 1 a las 10:00 · interrumpido", "sin Parar: " + otra);
  }));
