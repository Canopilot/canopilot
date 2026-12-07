// Con el master caído, los chips no conservan En objetivo/Prendida/Pedido ON.
await test("master caído: Estado conserva datos grises con su hora y recupera las etiquetas", async () => {
  await conEstado((s) => {
    s.time = {...s.time, local: "2026-11-25 13:42:05", synced: true};
    s.outputs.forEach((o, i) => {
      o.on = true; o.observed = true; o.command_pending = false;
      if (i === 1) o.on = false; // Antes del corte también hay una observación «Prendida» junto a una orden distinta.
      o.manual = i === 0; o.owner = i === 0 ? "manual" : "auto";
      if (o.manual) { o.manual_cmd = {on: true}; o.effective_command = {on: true}; }
    });
  }, async () => {
    const fetch0 = window.fetch;
    const etiquetas = () => $$("#app .estado-metrica, #app [data-salida-estado], #app .salidas-resumen .pill");
    const antes = etiquetas().map((e) => e.textContent);
    const lecturas = $$("#app .metric .big").map((e) => e.textContent);
    assert(antes.length > 3, "faltan tarjetas o salidas para probar el corte");
    const fallar = () => { window.fetch = (u, o) => String(u).endsWith("/cp/api/state") ? Promise.reject(new TypeError("corte simulado")) : fetch0(u, o); };
    try {
      fallar();
      try { await api("state"); } catch {}
      assert($("#app").dataset.masterOffline === "true", "no registró el corte");
      const muestra = h("span", {style: "color:var(--muted)"}, "gris");
      $("#app").append(muestra);
      const gris = getComputedStyle(muestra).color;
      muestra.remove();
      etiquetas().forEach((e) => {
        assert(e.textContent === "Último dato 13:42", "conserva estado actual: «" + e.textContent + "»");
        assert(getComputedStyle(e).color === gris, "conserva color de estado actual: " + getComputedStyle(e).color);
      });
      assert(JSON.stringify($$("#app .metric .big").map((e) => e.textContent)) === JSON.stringify(lecturas), "el corte borró las últimas lecturas");
      $$("#app .salida .pill, #app .salida>summary .mute, #app .salidas-resumen .pill").filter(visible).forEach((e) =>
        assert(!/Prendida|Pedido ON|Orden confirmada/.test(e.textContent), "conserva estado visible: " + e.textContent));
      $$("#app [data-confirmacion-manual]").forEach((e) => assert(!/Pedido ON|Orden confirmada|Manual · (Prendid|ON\b)/.test(e.textContent), "manual conserva pedido: " + e.textContent));
      window.fetch = fetch0;
      await api("state");
      assert($("#app").dataset.masterOffline === "false", "no recuperó conexión");
      assert(JSON.stringify(etiquetas().map((e) => e.textContent)) === JSON.stringify(antes), "no restauró etiquetas al volver los datos");
      fallar();
      try { await api("state"); } catch {}
      assert(etiquetas().every((e) => e.textContent === "Último dato 13:42"), "segundo corte perdió la hora del dato");
    } finally {
      window.fetch = fetch0;
      await api("state");
    }
  });
});
