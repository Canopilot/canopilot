  // En Riego Hoy, con la preparación de la zona a la vista, el máximo se dice una sola vez (la
  // línea «Máximo: …» con su «Cambiar»): ni la nota bajo la cantidad ni el aviso de máximo lo repiten. Lo que comparten
  // todas las zonas del equipo es un dato y va una vez, junto al máximo de la preparación.
  const r2Visible = (el) => (el?.innerText || "").replace(/\s+/g, " ").trim();
  const r2ZonaHoy = async (zona) => {
    const card = await until(() => $('[data-riego="ahora"]'), "la tarjeta de riego");
    const sel = $("[data-zona-riego]", card);
    sel.value = String(zona);
    sel.dispatchEvent(new Event("input"));
    sel.dispatchEvent(new Event("change"));
    await until(() => $(`[data-riego="ahora"] [data-preparacion-zona="${zona}"]`), "la preparación en Hoy");
    return $('[data-riego="ahora"]');
  };
  const r2Zonas = (max) => ({pump: "riego/bomba", pressure_switch: false,
    zones: [{zone: 1, valve: "riego/zona1", device: "riego", max_s: max, flow_ml_min: 0, missing: max > 0 ? [] : ["max_zero"], ready: max > 0}]});

  await test("Riego Hoy con preparación dice el máximo una vez, sin la nota de la cantidad", () => conRiego(async (fx) => {
    fx.data.state.irrigation = {...fx.data.state.irrigation, running: false, queue: [], test: null};
    fx.data["irrigation/zones"] = r2Zonas(30);
    await abrir("riego", true);
    const card = await r2ZonaHoy(1);
    const texto = r2Visible(card);
    assert($$('[data-prep="maximo"]', card).length === 1 && /Máximo: 30 s/.test(texto), "la preparación no dice el máximo: " + texto);
    assert(!/Máximo de la zona/.test(texto), "el máximo se dice dos veces: " + texto);
    const compartido = texto.match(/compartido por todas las zonas de/gi) || [];
    assert(compartido.length === 1 && /compartido por todas las zonas de/.test(r2Visible($('[data-prep="maximo"]', card))),
      "«compartido por todas las zonas» no va una vez junto al máximo: " + texto);
  }));

  await test("Riego Hoy con el máximo en 0 lo dice una vez, con un solo «Cambiar», y no deja regar", () => conRiego(async (fx) => {
    fx.data.state.irrigation = {...fx.data.state.irrigation, running: false, queue: [], test: null};
    fx.data.devices.devices[0].settings = [zonaMax(0)];
    fx.data["irrigation/zones"] = r2Zonas(0);
    await abrir("riego", true);
    const card = await r2ZonaHoy(1);
    const texto = r2Visible(card);
    assert(!/Máximo de la zona/.test(texto) && !$("[data-aviso-max] p", card), "el máximo se dice dos veces: " + texto);
    const cambiar = $$("a", card).filter((a) => /Cambiar/.test(a.textContent) && (a.getAttribute("href") || "").includes("riego"));
    assert(cambiar.length === 1, "«Cambiar» del máximo aparece " + cambiar.length + " veces: " + texto);
    assert($("button.regar-ya", card)?.disabled, "Regar quedó habilitado con el máximo en 0");
  }));
