  // «Se cayó la sala»: la ventana se configura en Ajustes › Avisos (0-10 min, de fábrica 0 = apagado), el aviso del master se
  // traduce entero y cada aviso que salió por Telegram dice si llegó («entregado HH:MM») o no («sin entregar»).
  const f295Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();
  await test("Ajustes muestra la ventana de la sala caída, valida 0-10 y la guarda", async () => {
    const base = await get("settings");
    const f0 = window.fetch, posts = [];
    window.fetch = (u, o) => {
      if (String(u).endsWith("/cp/api/settings")) {
        if (o?.method === "POST") posts.push(JSON.parse(o.body));
        return Promise.resolve(new Response(JSON.stringify(o?.method === "POST" ? {ok: true} : {...base, room_down_min: 0})));
      }
      return f0(u, o);
    };
    try {
      await abrir("ajustes"); abrirEditores();
      const input = await until(() => $('[data-campo="room_down_min"]'), "la ventana de la sala caída");
      assert(Number(input.value) === 0, "de fábrica 0: " + input.value);
      input.value = "11"; input.dispatchEvent(new Event("input", {bubbles: true}));
      await until(() => /entre 0 y 10/.test(f295Texto(input.closest(".field") || input.parentElement)), "el error de 11");
      input.value = "0"; input.dispatchEvent(new Event("input", {bubbles: true}));
      assert(/Apagado: no avisa/.test(f295Texto($('[data-aviso-estado="room_down_min"]'))), "0 no dice que apaga");
      input.value = "5"; input.dispatchEvent(new Event("input", {bubbles: true}));
      await clic(guardarPantalla());
      await until(() => posts.length === 1, "guardar la ventana");
      assert(posts[0].room_down_min === 5, "no manda la ventana: " + JSON.stringify(posts[0]));
    } finally { window.fetch = f0; }
  });

  await test("el aviso de la sala caída se traduce y muestra si se entregó", async () => {
    const ahora = Math.floor(Date.now() / 1000);
    const alertas = {active: [
      {key: "sala-caida", text: "Se cayó la sala: 5 equipos sin señal desde las 10:01", epoch: ahora - 60, age_s: 60, delivery: {ok: true, epoch: ahora - 55}},
      {key: "sin-senal:otro", text: "otro sin señal", epoch: ahora - 30, age_s: 30, delivery: {ok: false}}],
      history: [], watch: [{id: "room_down", state: "on"}], notify: {telegram: true, failed: false, local_only: []}};
    await conEstado(() => {}, async () => {
      await abrir("estado", true);
      const ok = await until(() => $('[data-portada="avisos"] [data-entrega="ok"]'), "el «entregado»");
      assert(/^entregado \d\d:\d\d$/.test(f295Texto(ok)), "entregado: " + f295Texto(ok));
      const falla = $('[data-portada="avisos"] [data-entrega="falla"]');
      assert(falla && f295Texto(falla) === "sin entregar", "sin entregar: " + f295Texto(falla));
      const vigila = await until(() => $('[data-portada="avisos"] [data-avisos-cobertura]'), "la cobertura");
      assert(/Se cayó la sala/.test(f295Texto(vigila)), "vigila: " + f295Texto(vigila));
    }, "estado", {alerts: alertas});
    for (const [texto, esperado] of [
      ["Se cayó la sala: 5 equipos sin señal desde las 10:01", "Room down: 5 devices without signal since 10:01"],
      ["Se cayó la sala: 4 equipos sin señal hace 7 min", "Room down: 4 devices without signal for 7 min"],
      ["El master estuvo sin atender 10 min (5 equipos sin señal)", "The master was not attending for 10 min (5 devices without signal)"],
      ["Volvió la sala tras 4 min", "The room is back after 4 min"]]) {
      const t = TRADUCCIONES_AVISOS.find(({re}) => re.test(texto));
      assert(t && texto.replace(t.re, t.en) === esperado, "sin traducción: " + texto + " → " + (t ? texto.replace(t.re, t.en) : "nada"));
    }
  });
