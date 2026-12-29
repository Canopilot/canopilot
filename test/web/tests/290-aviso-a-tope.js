  // Aviso «a tope», resumen del día anterior por equipo regulado. El umbral (de fábrica
  // 90 %) se configura en Ajustes › Avisos; la vigilancia lo nombra y el aviso del master se traduce con su clave.
  const f290Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();
  await test("Ajustes muestra el umbral, valida 0 o 50-100 y lo guarda", async () => {
    const base = await get("settings");
    const f0 = window.fetch, posts = [];
    window.fetch = (u, o) => {
      if (String(u).endsWith("/cp/api/settings")) {
        if (o?.method === "POST") posts.push(JSON.parse(o.body));
        return Promise.resolve(new Response(JSON.stringify(o?.method === "POST" ? {ok: true} : {...base, duty_high_pct: 90})));
      }
      return f0(u, o);
    };
    try {
      await abrir("ajustes"); abrirEditores();
      const input = await until(() => $('[data-campo="duty_high_pct"]'), "el umbral del equipo a tope");
      assert(Number(input.value) === 90, "de fábrica 90: " + input.value);
      input.value = "40"; input.dispatchEvent(new Event("input", {bubbles: true}));
      await until(() => /entre 50 y 100/.test(f290Texto(input.closest(".field") || input.parentElement)), "el error de 40");
      input.value = "0"; input.dispatchEvent(new Event("input", {bubbles: true}));
      assert(/Apagado: no avisa/.test(f290Texto($('[data-aviso-estado="duty_high_pct"]'))), "0 no dice que apaga");
      input.value = "85"; input.dispatchEvent(new Event("input", {bubbles: true}));
      await clic(guardarPantalla());
      await until(() => posts.length === 1, "guardar el umbral");
      assert(posts[0].duty_high_pct === 85, "no manda el umbral: " + JSON.stringify(posts[0]));
    } finally { window.fetch = f0; }
  });

  await test("la vigilancia lo nombra y el aviso del master tiene traducción entera", async () => {
    const alertas = {active: [], history: [], watch: [{id: "duty_high", state: "on"}], notify: {telegram: true, failed: false, local_only: []}};
    await conEstado(() => {}, async () => {
      await abrir("estado", true);
      const vigila = await until(() => $('[data-portada="avisos"] [data-avisos-cobertura]'), "la cobertura");
      assert(f290Texto(vigila) === "Vigila: Equipo prendido casi todo el día.", "vigila: " + f290Texto(vigila));
    }, "estado", {alerts: alertas});
    // Sin rótulo va el rol («el deshumidificador»), que se traduce; un rótulo queda como está.
    for (const [texto, esperado] of [
      ["Ayer el deshumidificador estuvo prendido 94 % del tiempo: revisar el equipo (puede no dar abasto, tener el tanque lleno, una falla o estar apagado)",
        "Yesterday the dehumidifier was on 94 % of the time: check the device (it may be undersized, have a full tank, a fault or be switched off)"],
      ["Ayer Humi chico estuvo prendido 92 % del tiempo: revisar el equipo (puede no dar abasto, tener el tanque vacío, una falla o estar apagado)",
        "Yesterday Humi chico was on 92 % of the time: check the device (it may be undersized, have an empty tank, a fault or be switched off)"],
      ["Ayer el extractor · Salida 2 estuvo prendido 91 % del tiempo: revisar el equipo (puede no dar abasto, tener una falla o estar apagado)",
        "Yesterday the extractor · Salida 2 was on 91 % of the time: check the device (it may be undersized, have a fault or be switched off)"]]) {
      const t = TRADUCCIONES_AVISOS.find(({re}) => re.test(texto));
      assert(t && texto.replace(t.re, t.en) === esperado, "sin traducción: " + texto + " → " + (t ? texto.replace(t.re, t.en) : "nada"));
    }
  });
