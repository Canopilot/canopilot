  // El master registra de dónde vino un manual (manual_by). Hoy la
  // única fuente es la web (POST /manual; Telegram, atajos y reglas no crean manuales), así que la web no muestra el
  // origen: sí el plazo y el dueño, que ya se veían.
  await test("con la web como única fuente, la línea del manual no dice el origen y sí el plazo", async () => {
    await p5Cuarto(p5Manual({manual_remaining_s: 600, manual_by: "web"}), async () => {
      await abrir("estado", true);
      const linea = $(`#app [data-salida-manual="${P5_KEY}"]`);
      assert(linea && visible(linea), "no se ve la línea del manual");
      assert(/^Quedan 10\s?min/.test(p5Texto(linea)), "no dice cuánto queda: " + p5Texto(linea));
      assert(!/desde la web|web/i.test(p5Texto(linea)), "dice un origen que no distingue nada: " + p5Texto(linea));
    });
  });

  // El master real: un manual pedido por la API HTTP de la web sale en /state con manual_by "web".
  await test("el master publica manual_by \"web\" para un manual pedido por la API", async () => {
    const st = await get("state");
    const salida = (st.outputs || []).find((o) => !o.manual && typeof o.key === "string" && !/riego|co2/.test(o.key));
    assert(salida, "el arnés no tiene una salida para probar");
    try {
      const r = await post("manual", {output: salida.key, on: false});
      assert(!r.error, "el master no registró el manual: " + r.error);
      const despues = await until(async () => ((await get("state")).outputs || []).find((o) => o.key === salida.key && o.manual), "el manual en /state");
      assert(despues.manual_by === "web", "el master no dice de dónde vino el manual: " + JSON.stringify(despues.manual_by));
    } finally { await post("auto", {output: salida.key}); }
  });
