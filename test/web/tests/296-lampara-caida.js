  // «Lámpara caída»: el porcentaje se configura en Ajustes › Avisos (0 o 5-90, de fábrica 0) y el aviso del master se traduce entero.
  const f296Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();
  await test("Ajustes muestra el porcentaje de la lámpara caída, valida 0 o 5-90 y lo guarda", async () => {
    const base = await get("settings");
    const f0 = window.fetch, posts = [];
    window.fetch = (u, o) => {
      if (String(u).endsWith("/cp/api/settings")) {
        if (o?.method === "POST") posts.push(JSON.parse(o.body));
        return Promise.resolve(new Response(JSON.stringify(o?.method === "POST" ? {ok: true} : {...base, lamp_drop_pct: 0})));
      }
      return f0(u, o);
    };
    try {
      await abrir("ajustes"); abrirEditores();
      const input = await until(() => $('[data-campo="lamp_drop_pct"]'), "el porcentaje de la lámpara caída");
      assert(Number(input.value) === 0, "de fábrica 0: " + input.value);
      assert(/Apagado: no avisa/.test(f296Texto($('[data-aviso-estado="lamp_drop_pct"]'))), "0 no dice que apaga");
      input.value = "2"; input.dispatchEvent(new Event("input", {bubbles: true}));
      await until(() => /entre 5 y 90/.test(f296Texto(input.closest(".field") || input.parentElement)), "el error de 2");
      input.value = "15"; input.dispatchEvent(new Event("input", {bubbles: true}));
      await clic(guardarPantalla());
      await until(() => posts.length === 1, "guardar el porcentaje");
      assert(posts[0].lamp_drop_pct === 15, "no manda el porcentaje: " + JSON.stringify(posts[0]));
    } finally { window.fetch = f0; }
  });

  await test("el aviso de la lámpara caída tiene traducción entera", async () => {
    for (const [texto, esperado] of [
      ["Lámpara caída: la luz medida bajó 15 % o más en todos los sensores hace 10 min", "Lamp down: the measured light dropped 15 % or more in all sensors for 10 min"],
      ["La luz medida volvió", "The measured light is back"]]) {
      const t = TRADUCCIONES_AVISOS.find(({re}) => re.test(texto));
      assert(t && texto.replace(t.re, t.en) === esperado, "sin traducción: " + texto + " → " + (t ? texto.replace(t.re, t.en) : "nada"));
    }
  });
