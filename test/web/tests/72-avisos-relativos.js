// umbrales relativos configurables sin tocar las protecciones absolutas.
await test("ajustes: desvíos sostenidos muestran defaults y se guardan", async () => {
  const base = await get("settings");
  const campos = {relative_temp_c: 5, relative_rh_pct: 15, relative_co2_ppm: 500, relative_sustain_min: 15};
  const f0 = window.fetch, posts = [];
  window.fetch = (u, o) => {
    if (String(u).endsWith("/cp/api/settings")) {
      if (o?.method === "POST") posts.push(JSON.parse(o.body));
      return Promise.resolve(new Response(JSON.stringify(o?.method === "POST" ? {ok: true} : {...base, ...campos})));
    }
    return f0(u, o);
  };
  try {
    await abrir("ajustes"); abrirEditores();
    for (const [key, value] of Object.entries(campos)) {
      const input = $('[data-campo="' + key + '"]');
      assert(input && Number(input.value) === value, "falta default de " + key);
    }
    const temp = $('[data-campo="relative_temp_c"]');
    temp.value = "0"; temp.dispatchEvent(new Event("input", {bubbles: true}));
    await clic(guardarPantalla());
    await until(() => posts.length === 1, "guardar umbrales relativos");
    assert(posts[0].relative_temp_c === 0, "no permite desactivar temperatura");
    assert(posts[0].relative_rh_pct === 15 && posts[0].relative_co2_ppm === 500 && posts[0].relative_sustain_min === 15, "perdió umbrales al guardar");
  } finally { window.fetch = f0; }
});
await test("avisos: todos los desvíos relativos y recuperaciones tienen traducción completa", async () => {
  for (const text of ["Temperatura sobre el objetivo", "Temperatura bajo el objetivo", "Humedad sobre el objetivo", "Aire seco respecto del objetivo", "CO2 sobre el objetivo"])
    assert(TRADUCCIONES_AVISOS.some(({re}) => re.test(text + ": 18,6 °C en Cultivo (objetivo 25 °C) durante 15 min")), "falta traducción: " + text);
  assert(TRADUCCIONES_AVISOS.some(({re}) => re.test("Desvío respecto del objetivo resuelto en Cultivo")), "falta traducción de recuperación");
});
