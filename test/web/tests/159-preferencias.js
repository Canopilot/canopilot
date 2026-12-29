  {
    const conPreferencias = async (fn) => {
      await enviarPreferencias();
      const room = (await get("state")).room, key = clavePreferencias(room);
      const local = localStorage.getItem(key), antes = await get("views"), f0 = window.fetch;
      try { await fn(room, key); }
      finally {
        await enviarPreferencias().catch(() => {});
        window.fetch = f0;
        await post("views", {...antes, pantalla: antes.pantalla || {}});
        preferenciasSinStorage.delete(room);
        if (local === null) localStorage.removeItem(key); else localStorage.setItem(key, local);
      }
    };

    await test("preferencias globales: migra un master vacío una sola vez y conserva ultima local", () => conPreferencias(async (room, key) => {
      const f0 = window.fetch, posts = [];
      let master = {views: []};
      window.fetch = (u, o) => {
        if (!String(u).endsWith("/cp/api/views")) return f0(u, o);
        if (o?.method === "POST") { master = JSON.parse(o.body); posts.push(master); }
        return Promise.resolve(new Response(JSON.stringify(master)));
      };
      const portada = portadaPorDefecto(); portada.visibles = portada.visibles.filter((id) => id !== "riego");
      const vista = {id: "migrada", nombre: "Migrada", keys: ["clima/temp"]};
      localStorage.setItem(key, JSON.stringify({vistas: [vista], portada, salidasVista: [], ultima: {hours: 6}}));
      await sincronizarPreferencias(); await sincronizarPreferencias();
      assert(posts.length === 1 && master.views[0].id === vista.id, "no migró las vistas una sola vez");
      assert(!master.pantalla.portada.visibles.includes("riego") &&master.pantalla.salidas.length === 0, "perdió portada o la selección vacía");
      assert(!("ultima" in master.pantalla) && leerPreferencias(room).ultima.hours === 6, "compartió o borró ultima");
      assert(leerPreferencias(room).vistas.length === 0, "no retiró la migración local");
    }));

    await test("preferencias globales: debounce, vistas frescas y reintento tras un POST fallido", () => conPreferencias(async (room) => {
      const f0 = window.fetch, posts = [];
      let falla = true;
      window.fetch = (u, o) => {
        if (!String(u).endsWith("/cp/api/views")) return f0(u, o);
        if (o?.method === "POST") {
          posts.push(JSON.parse(o.body));
          return Promise.resolve(new Response(JSON.stringify(falla ? {error: "sin disco"} : posts.at(-1)), {status: falla ? 503 : 200}));
        }
        return Promise.resolve(new Response(JSON.stringify({views: [{id: "otro", nombre: "Otro dispositivo", keys: []}]})));
      };
      const pref = leerPreferencias(room);
      for (let n = 0; n < 3; n++) { pref.salidasVista = ["salida/" + n]; escribirPreferencias(room, pref); }
      assert(!posts.length, "el POST no espera al debounce");
      await enviarPreferencias().then(() => { throw new Error("aceptó el fallo de disco"); }, () => {});
      falla = false; await enviarPreferencias();
      assert(posts.length === 2 && posts.every((p) => p.pantalla.salidas.join() === "salida/2"), "no agrupó o reintentó la última elección");
      assert(!("views" in posts[1]) && !JSON.stringify(posts[1]).includes('"ultima"'), "reescribió las vistas o compartió ultima");
    }));

    await test("preferencias globales: ultima no revierte la pantalla remota y editar salidas conserva la portada remota", () => conPreferencias(async (room) => {
      const f0 = window.fetch, posts = [], portada = portadaPorDefecto();
      portada.visibles = portada.visibles.filter((id) => id !== "riego");
      window.fetch = (u, o) => {
        if (!String(u).endsWith("/cp/api/views")) return f0(u, o);
        if (o?.method === "POST") posts.push(JSON.parse(o.body));
        return Promise.resolve(new Response(JSON.stringify({views: [], pantalla: {portada, salidas: ["remota"], futuro: true}})));
      };
      const pref = leerPreferencias(room); pref.ultima = {hours: 6};
      escribirPreferencias(room, pref); await enviarPreferencias();
      assert(!("pantalla" in posts[0]), "guardar ultima volvió a publicar la pantalla cacheada");
      pref.salidasVista = ["elegida"]; escribirPreferencias(room, pref); await enviarPreferencias();
      assert(!posts[1].pantalla.portada.visibles.includes("riego") &&posts[1].pantalla.futuro && posts[1].pantalla.salidas.join() === "elegida",
        "editar salidas pisó otra preferencia del master");
    }));

    await test("preferencias globales: con cuota agotada usa el master y las ediciones de la sesión", () => conPreferencias(async (room, key) => {
      const f0 = window.fetch, set0 = Storage.prototype.setItem;
      localStorage.setItem(key, JSON.stringify({salidasVista: ["vieja"]}));
      window.fetch = (u, o) => String(u).endsWith("/cp/api/views")
        ? Promise.resolve(new Response(JSON.stringify({views: [], pantalla: {salidas: ["remota"]}}))) : f0(u, o);
      Storage.prototype.setItem = function(k, v) { if (k === key) throw new DOMException("lleno", "QuotaExceededError"); return set0.call(this, k, v); };
      try {
        await sincronizarPreferencias();
        assert(leerPreferencias(room).salidasVista.join() === "remota", "leyó la caché vieja después de fallar setItem");
        const pref = leerPreferencias(room); pref.salidasVista = ["editada"];
        escribirPreferencias(room, pref);
        assert(leerPreferencias(room).salidasVista.join() === "editada", "perdió la edición de la sesión sin almacenamiento");
        await enviarPreferencias();
      } finally { Storage.prototype.setItem = set0; }
    }));

    await test("preferencias globales: arranque sin caché y visibilitychange toman portada y salidas del master", () => conPreferencias(async (room, key) => {
      const portada = portadaPorDefecto(); portada.visibles = portada.visibles.filter((id) => id !== "riego");
      const antes = await get("views");
      await post("views", {views: antes.views, pantalla: {portada, salidas: ["potencia/co2"]}});
      localStorage.removeItem(key);
      const marco = document.createElement("iframe");
      marco.src = location.pathname + "#estado"; document.body.append(marco);
      try {
        await until(() => marco.contentDocument?.querySelector('[data-portada="salidas"]'), "el arranque del otro navegador", 12000);
        const pref = leerPreferencias(room);
        assert(!pref.portada.visibles.includes("riego") && pref.salidasVista.join() === "potencia/co2", "el arranque no tomó las preferencias del master");
      } finally { marco.remove(); }
      const pref = leerPreferencias(room); pref.ultima = {hours: 12}; localStorage.setItem(key, JSON.stringify(pref));
      await post("views", {views: antes.views, pantalla: {portada: portadaPorDefecto(), salidas: []}});
      document.dispatchEvent(new Event("visibilitychange"));
      await until(() => leerPreferencias(room).portada.visibles.includes("riego") && leerPreferencias(room).salidasVista?.length === 0,
        "las preferencias al volver a la pestaña");
      assert(leerPreferencias(room).ultima.hours === 12, "la lectura del master pisó ultima");
    }));

    await test("volver a la pestaña sin cambios en el master no rearma Estado", async () => {
      location.hash = "#estado";
      await until(() => $('#app [data-portada="salidas"]'), "Estado");
      await sincronizarPreferencias();
      const marca = $("#app").firstElementChild;
      document.dispatchEvent(new Event("visibilitychange"));
      await sleep(1500);
      assert($("#app").firstElementChild === marca, "volver a la pestaña rearmó Estado (scroll y detalles abiertos se pierden)");
    });
  }
