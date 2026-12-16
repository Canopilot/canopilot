  // Tiempos y contacto de una salida de la Potencia en «Configurar CHN», con cualquier función.
  // El primero corre contra el master real del sim y la Potencia simulada «tiempos» (puerto base+6), que como el firmware
  // reemplaza los cuatro tiempos al escribir el piso.
  const ptNodo = {entity: "switch/Salida 6"}, ptNombres = ["piso apagado", "min prendido", "min apagado", "max prendido", "descanso"];
  const ptEquipo = async () => (await get("devices")).devices.find((d) => d.id === "pt6");
  const ptLeidos = (d) => ptNombres.map((c) => d?.settings?.find((s) => s.entity === "number/Salida 6 " + c)?.value);
  const ptNC = (d) => Number(d?.settings?.find((s) => s.entity === "switch/Salida 6 NC")?.value);
  const ptCard = () => $('#app details.equipo[data-device-id="pt6"]');
  const ptTiempo = (raiz, campo) => $(`[data-tiempo="${campo}"]`, raiz);
  const ptAbrir = async () => {
    await abrir("estado", true);
    location.hash = "#dispositivos/pt6?configurar-salidas=pt6";
    await until(() => ptCard()?._editor?.(), "el editor de salidas de pt6", 15000);
    const familia = $('[data-familia="potencia"]', ptCard());  // un alta puede preguntar para qué es el equipo
    if (visible(familia)) await clic(familia);
    await until(() => p12Fila(ptCard(), ptNodo.entity), "la fila CH6", 15000);
    const fila = p12Fila(ptCard(), ptNodo.entity);
    $("details[data-borne-config]", fila).open = true;
    return fila;
  };
  const ptGuardar = async () => {
    await clic($("[data-revisar]", ptCard()));
    const revision = p12Texto($("[data-revisar-tiempos]", ptCard()));
    await clic($("[data-guardar-salidas]", ptCard()));
    return revision;
  };
  // Un editor que se cierra dice que el guardado terminó, tiempos incluidos.
  const ptEspera = async (esperado, nc, que) => {
    await until(() => !ptCard()?._editor?.(), que + ": el editor no se cerró: " + p12Texto(ptCard()).slice(-300), 25000);
    const d = await ptEquipo();
    assert(JSON.stringify(ptLeidos(d)) === JSON.stringify(esperado) && ptNC(d) === nc, `${que}: quedó ${JSON.stringify(ptLeidos(d))} NC ${ptNC(d)}; se esperaba ${JSON.stringify(esperado)} NC ${nc}`);
    return d.links.find((l) => l.entity === ptNodo.entity);
  };

  await test("potencia: una salida «Otro» muestra y guarda sus tiempos y NA/NC en el nodo; un cambio de función no los pisa", async () => {
    const antes = (await get("devices")).devices, puerto = antes.find((d) => d.id === "clima1").port + 6;
    try {
      await post("devices/add", {driver: "esphome", host: "127.0.0.1", port: puerto, id: "pt6"});
      await until(async () => ptLeidos(await ptEquipo()).every((v) => v === 0), "los ajustes del nodo", 20000);

      // Alta con «Otro» y NC: el master no escribe ajustes en un equipo sin confirmar, así que van después.
      let fila = await ptAbrir();
      await elegir(p12Sel(ptCard(), ptNodo.entity), "otro");
      await escribir($("[data-salida-label]", fila), "Deshu 30 L");
      const rotulo = () => p12Texto($("[data-contacto-nc]", fila).closest("label"));
      assert(rotulo() === "Normalmente abierto (NA)", "el contacto en NA dice: " + rotulo());
      await clic($("[data-contacto-nc]", fila));
      assert(rotulo() === "Normalmente cerrado (NC)", "el contacto en NC dice: " + rotulo());
      await ptGuardar();
      await ptEspera([0, 0, 0, 0, 0], 1, "Alta");

      // «Otro» sin cambiar la función: piso, un tiempo propio y el contacto.
      fila = await ptAbrir();
      assert(p12Sel(ptCard(), ptNodo.entity).value === "otro" && visible($("[data-piso]", fila)) && visible($("[data-contacto-nc]", fila)), "«Otro» no muestra el piso y el contacto");
      assert(ptNombres.slice(1).every((c) => visible(ptTiempo(fila, c))), "«Otro» no muestra los cuatro tiempos");
      await clic($("[data-piso]", fila));
      assert(ptTiempo(fila, "min prendido").value === "300" && ptTiempo(fila, "descanso").value === "900", "el piso no muestra los tiempos que carga");
      await escribir(ptTiempo(fila, "min apagado"), "420");
      await clic($("[data-contacto-nc]", fila));
      const revision = await ptGuardar();
      assert(revision === "Piso apagado 0 → 180 s · Mínimo prendido 0 → 300 s · Mínimo apagado 0 → 420 s · Descanso 0 → 900 s", "revisión: " + revision);
      let link = await ptEspera([180, 300, 420, 0, 900], 0, "Otro");
      assert(link.role === "otro" && link.label === "Deshu 30 L", "el enlace cambió: " + JSON.stringify(link));

      // «Sólo manual y reglas»: el master saca el piso al cambiar la función; los tiempos escritos quedan.
      fila = await ptAbrir();
      await elegir(p12Sel(ptCard(), ptNodo.entity), "@sin_funcion");
      assert(visible(ptTiempo(fila, "min apagado")) && !$("[data-piso]", fila).checked && ptTiempo(fila, "min apagado").value === "0", "«Sólo manual y reglas» no muestra lo que va a quedar");
      await escribir(ptTiempo(fila, "min prendido"), "60");
      await ptGuardar();
      link = await ptEspera([0, 60, 0, 0, 0], 0, "Sólo manual y reglas");
      assert(!link?.role, "quedó con función: " + JSON.stringify(link));

      // Deshumidificador: el piso lo pone el master y el tiempo propio se escribe después.
      fila = await ptAbrir();
      await elegir(p12Sel(ptCard(), ptNodo.entity), "deshumidificador");
      assert(!visible($("[data-piso]", fila)) && ptTiempo(fila, "min apagado").value === "300", "el compresor no muestra el perfil del piso");
      await escribir(ptTiempo(fila, "min apagado"), "100");
      assert($("[data-revisar]", ptCard()).disabled && /necesita 180/.test(p12Texto(fila)), "aceptó menos de 180 s con la protección puesta");
      await escribir(ptTiempo(fila, "min apagado"), "600");
      await ptGuardar();
      // La sala ya tiene un deshumidificador: el guardado pregunta.
      await clic(await until(() => $$("button", ptCard()).find((b) => b.textContent.trim() === "Guardar igual"), "la pregunta por la función repetida"));
      link = await ptEspera([180, 300, 600, 0, 900], 0, "Deshumidificador");
      assert(link.role === "deshumidificador" && link.protection !== false, "el enlace del compresor: " + JSON.stringify(link));
    } finally {
      await post("devices/remove", {id: "pt6"});
      location.hash = "#estado";
    }
  });

  const ptPot = (rol = "otro", extra = {}) => p12Pot({seen: ["switch/Salida 6"], settings: [p12Aj("switch/Salida 6 NC", 0), p12Aj("number/Salida 6 piso apagado", 0, {min: 0, max: 180, unit: "s", step: 180}),
    ...ptNombres.slice(1).map((c) => p12Aj("number/Salida 6 " + c, 0, {min: 0, max: 7200, unit: "s", step: 1}))],
    links: [{entity: "switch/Salida 6", key: "pot12/seis", role: rol, label: "Seis"}], ...extra});

  await test("potencia: los tiempos van con toda función salvo sin uso, válvula de CO₂ y sin elegir; un firmware sin piso no los muestra", async () => {
    const card = await p12Abrir(ptPot());
    try {
      const fila = p12Fila(card, "switch/Salida 6"), sel = p12Sel(card, "switch/Salida 6"), vistos = [], faltan = [];
      $("details[data-borne-config]", fila).open = true;
      for (const o of [...sel.options].filter((x) => !x.hidden)) {
        sel.value = o.value; sel.dispatchEvent(new Event("change", {bubbles: true}));
        (visible(ptTiempo(fila, "min apagado")) ? vistos : faltan).push(o.value);
      }
      assert(["otro", "@sin_funcion", "luz", "extractor", "deshumidificador", "calefactor"].every((r) => vistos.includes(r)), "con tiempos: " + vistos.join(", "));
      assert(faltan.every((r) => ["", "@no_uso", "@lampara", "co2_valvula"].includes(r)) && faltan.includes("@no_uso"), "sin tiempos: " + faltan.join(", "));
    } finally { card.remove(); }
    const viejo = ptPot();
    viejo.settings = viejo.settings.filter((s) => !/piso apagado/.test(s.entity));
    const c2 = await p12Abrir(viejo);
    try { assert(!visible(ptTiempo(p12Fila(c2, "switch/Salida 6"), "min apagado")) && $("[data-contacto-nc]", c2), "un firmware sin piso muestra los tiempos o perdió el contacto"); }
    finally { c2.remove(); }
  });

  await test("potencia: si un tiempo falla con las salidas ya guardadas, lo dice y «Reintentar» manda sólo lo que falta", async () => {
    const d = ptPot("extractor"), m = p12Mock(d, "number/Salida 6 descanso"), card = await p12Abrir(d);
    try {
      const fila = p12Fila(card, "switch/Salida 6");
      await elegir(p12Sel(card, "switch/Salida 6"), "otro");
      await escribir(ptTiempo(fila, "min prendido"), "60");
      await escribir(ptTiempo(fila, "descanso"), "120");
      await clic($("[data-revisar]", card));
      await clic($("[data-guardar-salidas]", card));
      const fallo = await until(() => !$("[data-fallo-ajuste]", card).hidden && $("[data-fallo-ajuste]", card), "el aviso del tiempo que falta");
      assert(/Las salidas se guardaron\. CH6 · descanso falta/.test(p12Texto(fallo)), "aviso: " + p12Texto(fallo));
      const rutas = m.posts.map((p) => p.body.entity || p.ruta);
      assert(JSON.stringify(rutas) === JSON.stringify(["devices/confirm", "number/Salida 6 min prendido", "number/Salida 6 descanso"]), "orden: " + rutas.join(", "));
      await clic($("[data-reintentar-ajustes]", card));
      await until(() => m.posts.length === 4, "el reintento");
      assert(m.posts[3].body.entity === "number/Salida 6 descanso" && m.posts[3].body.value === 120, "el reintento mandó " + JSON.stringify(m.posts[3]));
    } finally { m.fin(); card.remove(); }
  });
