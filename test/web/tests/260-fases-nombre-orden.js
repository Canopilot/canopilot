  // Fases: renombrar y mover. La web manda el pedido y el master decide (nombre vacío o repetido, lista que no coincide).
  const editorDeFase = (nombre) => $$("#app details.fase").find((d) => d.dataset.faseEditor === nombre);
  const botonMover = (nombre, sentido) => $(`[data-fase-mover="${sentido}"]`, editorDeFase(nombre));
  const ordenDelMaster = async () => (await get("phases")).phases.map((p) => p.name);

  await test("fases nombre y orden: subir, bajar y renombrar mandan su pedido; con cambios sin guardar esperan", () => conDiseno(async ({llamadas}) => {
    await abrir("fases", true);
    assert(botonMover("vege", "subir")?.disabled && !botonMover("vege", "bajar").disabled, "la primera fase se puede subir o no se puede bajar");
    assert(botonMover("continua", "bajar").disabled && !botonMover("continua", "subir").disabled, "la última fase se puede bajar o no se puede subir");
    assert(botonMover("sin-luz", "subir").getAttribute("aria-label") === "Subir " + nombreFase("sin-luz"), "el botón no dice qué fase sube");
    await clic(botonMover("continua", "subir"));
    const orden = await until(() => llamadas.find((x) => x.path === "phases/order"), "pedido de orden");
    assert(JSON.stringify(orden.body) === '{"names":["vege","continua","sin-luz"]}', "orden mal armado: " + JSON.stringify(orden.body));

    await abrir("fases", true);
    const card = editorDeFase("sin-luz");
    card.open = true;
    const nombre = campo(card, "Nombre"), renombrar = $("[data-fase-renombrar]", card);
    assert(nombre?.value === nombreFase("sin-luz") && renombrar.disabled, "Renombrar habilitado sin cambiar el nombre");
    await escribir(nombre, "  ");
    assert(!renombrar.disabled, "la web decide el nombre vacío en lugar del master");
    await escribir(nombre, "Esquejes");
    await clic(renombrar);
    const pedido = await until(() => llamadas.find((x) => x.path === "phases/rename"), "pedido de renombre");
    assert(JSON.stringify(pedido.body) === '{"from":"sin-luz","to":"Esquejes"}', "renombre mal armado: " + JSON.stringify(pedido.body));

    await abrir("fases", true);
    const vege = editorDeFase("vege");
    vege.open = true;
    await escribir(campo(vege, "Horas de luz"), 17);
    const otra = editorDeFase("sin-luz");
    otra.open = true;
    await escribir(campo(otra, "Nombre"), "Esquejes");
    assert(botonMover("sin-luz", "subir").disabled && botonMover("vege", "bajar").disabled, "mover descartaría cambios sin guardar");
    assert($("[data-fase-renombrar]", otra).disabled, "renombrar descartaría cambios sin guardar");
    assert(visible($("[data-fase-nombre] .nota.warn", otra)), "no dice por qué no se puede renombrar ni mover");
    await clic(botonMover("sin-luz", "subir"));
    assert(llamadas.filter((x) => x.path === "phases/order").length === 1, "movió con cambios sin guardar");
  }));

  await test("fases nombre y orden: el master renombra, rechaza un nombre repetido y guarda el orden", () => conFases(async () => {
    const antes = await ordenDelMaster();
    assert(antes.length >= 2, "el cuarto de prueba tiene menos de dos fases");
    const [primera, segunda] = antes;
    try {
      await abrir("fases", true);
      await clic(botonMover(primera, "bajar"));
      await until(async () => (await ordenDelMaster()).slice(0, 2).join() === [segunda, primera].join(), "el master no guardó el orden");
      await until(() => editorDeFase(primera) && $$("#app details.fase")[1] === editorDeFase(primera), "la pantalla no muestra el orden nuevo");

      const card = editorDeFase(primera);
      card.open = true;
      await escribir(campo(card, "Nombre"), segunda);
      await clic($("[data-fase-renombrar]", card));
      const error = await until(() => $(".error-guardar", card), "el error del master junto a Renombrar");
      assert(/ya hay una fase con ese nombre/.test(error.textContent), "no mostró el motivo del master: " + error.textContent);
      assert((await ordenDelMaster()).includes(primera), "un nombre repetido cambió la fase");

      await escribir(campo(card, "Nombre"), "Fase renombrada");
      await clic($("[data-fase-renombrar]", card));
      await until(async () => (await ordenDelMaster()).includes("Fase renombrada"), "el master no renombró");
      await until(() => editorDeFase("Fase renombrada"), "la pantalla no muestra el nombre nuevo");
    } finally {
      const ahora = await ordenDelMaster();
      if (ahora.includes("Fase renombrada")) await post("phases/rename", {from: "Fase renombrada", to: primera});
      await post("phases/order", {names: antes});
    }
    assert((await ordenDelMaster()).join() === antes.join(), "no se restauró el cuarto de prueba");
  }));
