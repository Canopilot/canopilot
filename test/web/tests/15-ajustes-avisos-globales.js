  // Los avisos de temperatura alta y baja viven en Ajustes › Avisos.
  // Helpers dentro de un bloque: todos los trozos corren dentro de un mismo IIFE y no pueden repetir nombres.
  {
    const TALTA = "Temperatura alta, avisar desde (°C)", TBAJA = "Temperatura baja, avisar por debajo de (°C)";
    // La sección de Ajustes es un plegable: se abre para que innerText vea lo de adentro.
    const avisosCard = () => { const c = $('#app [data-seccion-ajustes="avisos"]'); if (c) c.open = true; return c; };
    // Espía los POST de la app. Si responder devuelve una Response, esa respuesta reemplaza al master para ese POST.
    const espiarPosts = async (responder, fn) => {
      const f0 = window.fetch, posts = [];
      window.fetch = (u, o = {}) => {
        const ruta = String(u).split("/cp/api/")[1];
        if (o.method === "POST") {
          const body = JSON.parse(o.body);
          posts.push({ruta, body});
          const r = responder && responder(ruta, body);
          if (r) return Promise.resolve(r);
        }
        return f0(u, o);
      };
      try { await fn(posts); } finally { window.fetch = f0; }
    };
    const rechazo = (error) => new Response(JSON.stringify({error}), {status: 400, headers: {"Content-Type": "application/json"}});

    await test("avisos de temperatura: la alta y la baja están en Ajustes › Avisos y ya no en Ambiente", async () => {
      await abrir("controladores");
      assert(!campo($("#app"), TALTA) && !campo($("#app"), TBAJA), "Ambiente todavía muestra los avisos de temperatura");
      assert(!$$("#app .card").some((c) => $("h2", c)?.textContent === "Avisos globales"), "Ambiente todavía tiene «Avisos globales»");
      await abrir("ajustes");
      const card = avisosCard();
      assert(card, "Ajustes no tiene la sección Avisos");
      assert(campo(card, TALTA) && campo(card, TBAJA), "faltan los campos de temperatura en Ajustes › Avisos");
    });

    await test("avisos de temperatura: alta menor que baja bloquea Guardar en Ajustes sin llegar al master", async () => {
      const antes = await get("settings");
      try {
        await espiarPosts(null, async (posts) => {
          await abrir("ajustes");
          const card = avisosCard();
          await escribir(campo(card, TALTA), "30");
          await escribir(campo(card, TBAJA), "31");
          await sleep(50);
          assert(guardarPantalla().disabled && /menor que la alta/.test(card.innerText), "la baja sobre la alta tendría que bloquear Guardar: " + card.innerText);
          assert(posts.length === 0, "se mandó al master con la baja sobre la alta: " + JSON.stringify(posts));
        });
      } finally {
        await post("settings", {temp_high_c: antes.temp_high_c, temp_low_c: antes.temp_low_c});
      }
    });

    await test("avisos de temperatura: si el master rechaza alta y baja (400), el error va junto a Guardar y nada cambia", async () => {
      const antes = await get("settings");
      try {
        await espiarPosts((ruta) => ruta === "settings" ? rechazo("la temperatura alta tiene que ser mayor que la baja") : null, async (posts) => {
          await abrir("ajustes");
          const card = avisosCard();
          await escribir(campo(card, TALTA), "30");
          await escribir(campo(card, TBAJA), "20");
          await sleep(50);
          await clic(guardarPantalla());
          await until(() => $("#app .error-guardar"), "el error del master junto a Guardar");
          assert(/mayor que la baja/.test($("#app .error-guardar").textContent), "texto del error: " + $("#app .error-guardar").textContent);
          assert(posts.filter((p) => p.ruta === "settings").length === 1, "POST de settings: " + JSON.stringify(posts));
        });
        const despues = await get("settings");
        assert(despues.temp_high_c === antes.temp_high_c && despues.temp_low_c === antes.temp_low_c, "el 400 cambió el master: " + JSON.stringify(despues));
      } finally {
        await post("settings", {temp_high_c: antes.temp_high_c, temp_low_c: antes.temp_low_c});
      }
    });

    await test("avisos de temperatura: cambiar de fase no cambia la temperatura de aviso", async () => {
      const fases = await get("phases"), activa = fases.active, otra = fases.phases.find((p) => p.name !== activa);
      assert(otra, "hace falta otra fase para cambiar");
      const antes = await get("settings");
      try {
        await post("settings", {temp_high_c: 30, temp_low_c: 10});
        await post("phases/activate", {name: otra.name});
        assert((await get("phases")).active === otra.name, "no se activó la fase " + otra.name);
        const despues = await get("settings");
        assert(despues.temp_high_c === 30 && despues.temp_low_c === 10, "cambiar de fase movió los avisos: " + JSON.stringify(despues));
      } finally {
        await post("phases/activate", {name: activa});
        await post("settings", {temp_high_c: antes.temp_high_c, temp_low_c: antes.temp_low_c});
      }
    });

    await test("avisos de temperatura: guardar manda las dos temperaturas a settings con el resto de Avisos", async () => {
      const antes = await get("settings");
      try {
        await espiarPosts(null, async (posts) => {
          await abrir("ajustes");
          const card = avisosCard();
          await escribir(campo(card, TALTA), "30");
          await escribir(campo(card, TBAJA), "10");
          await sleep(50);
          await clic(guardarPantalla());
          await until(() => posts.some((p) => p.ruta === "settings"), "el POST de settings");
          const s = posts.find((p) => p.ruta === "settings").body;
          assert(s.temp_high_c === 30 && s.temp_low_c === 10, "valores enviados: " + JSON.stringify(s));
        });
      } finally {
        await post("settings", {temp_high_c: antes.temp_high_c, temp_low_c: antes.temp_low_c});
      }
    });
  }
