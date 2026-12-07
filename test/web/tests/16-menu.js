  // Menú de la web (comun-app.js: GRUPOS_MENU, pintarMenu) y su salida con cambios sin guardar.
  // Helpers dentro de un bloque: todos los trozos corren dentro de un mismo IIFE y no pueden repetir nombres.
  {
    // Grupos tal como quedan en #nav: un encabezado .nav-grupo y, debajo, sus enlaces.
    const grupos = (d = document) => {
      const out = [];
      for (const hijo of d.querySelectorAll("#nav > *")) {
        if (hijo.classList.contains("nav-grupo")) out.push({titulo: hijo.textContent, hrefs: []});
        else if (hijo.tagName === "A") out.at(-1)?.hrefs.push(hijo.getAttribute("href"));
      }
      return out;
    };
    const activas = () => $$("#nav a.on");
    const botonSalida = (texto) => { const b = $$(".aviso-salida button").find((x) => x.textContent === texto); assert(b, "falta el botón «" + texto + "» del aviso de salida"); return b; };

    // Marco de 1280 px (PC) con la app abierta: la barra va arriba del lateral y el menú no la repite (comun-app.js, EN_BARRA).
    const enMarcoPC = async (fn) => {
      const marco = document.createElement("iframe");
      marco.style.cssText = "position:fixed;left:0;top:0;width:1280px;height:900px;border:0;z-index:99;background:#fff";
      marco.src = location.pathname + "#estado";
      document.body.append(marco);
      try {
        const d = await until(() => marco.contentDocument?.querySelector("#nav a") && marco.contentDocument, "el menú en el marco de PC");
        await fn(d);
      } finally { marco.remove(); }
    };
    await test("menu: en celular, Más deja fuera Estado, Control y Gráficos, que ya están en la barra", async () => {
      await abrir("estado", true);
      const esperado = [
        ["Operar", ["#riego", "#camara"]],
        ["Cultivo", ["#fases", "#luces", "#aire"]],
        ["Equipos", ["#dispositivos"]],
        ["Sistema", ["#ajustes"]]];
      const real = grupos().map((g) => [g.titulo, g.hrefs]);
      assert(JSON.stringify(real) === JSON.stringify(esperado), "grupos del menú en celular: " + JSON.stringify(real));
    });
    await test("menu: en PC (1280 px) el menú tampoco repite Estado, Control y Gráficos, que están en la barra de arriba", async () => {
      await enMarcoPC(async (d) => {
        const esperado = [
          ["Operar", ["#riego", "#camara"]],
          ["Cultivo", ["#fases", "#luces", "#aire"]],
          ["Equipos", ["#dispositivos"]],
          ["Sistema", ["#ajustes"]]];
        const real = grupos(d).map((g) => [g.titulo, g.hrefs]);
        assert(JSON.stringify(real) === JSON.stringify(esperado), "grupos del menú en PC: " + JSON.stringify(real));
        const barra = [...d.querySelectorAll("#atajos > a")].map((a) => a.getAttribute("href"));
        assert(barra.includes("#estado") && barra.includes("#graficos") && d.defaultView.getComputedStyle(d.querySelector("#atajos")).display !== "none", "la barra de PC no muestra Estado y Gráficos: " + barra);
      });
    });

    await test("menu: #controladores y #reglas redirigen a Control › Ambiente y Control › Reglas", async () => {
      await abrir("controladores", true);
      assert(location.hash === "#control/ambiente", "#controladores no cayó en control/ambiente: " + location.hash);
      await abrir("reglas", true);
      assert(location.hash === "#control/reglas", "#reglas no cayó en control/reglas: " + location.hash);
    });

    await test("menu: #luces y #riego-config abren su propia pantalla", async () => {
      await abrir("luces", true);
      assert(location.hash === "#luces" && $("#app").dataset.pantalla === "luces", "#luces no abrió Luces: " + location.hash + " / " + $("#app").dataset.pantalla);
      await abrir("riego-config", true);
      assert(location.hash === "#riego-config" && $("#app").dataset.pantalla === "riego-config", "#riego-config no abrió su pantalla: " + location.hash + " / " + $("#app").dataset.pantalla);
    });

    await test("menu: la entrada activa es la pantalla, y en Reglas sólo el padre Control", async () => {
      await abrir("fases", true);
      let a = activas();
      assert(a.length === 1 && a[0].getAttribute("href") === "#fases" && a[0].getAttribute("aria-current") === "page", "activa en Fases: " + a.map((x) => x.getAttribute("href")));
      await abrir("reglas", true);
      a = activas();
      assert(a.length === 0 && !$("#nav a[aria-current=page]"), "Reglas quedó marcada en el menú: " + a.map((x) => x.getAttribute("href")));
      assert($('#atajos a[href="#control"]')?.getAttribute("aria-current") === "page", "el padre Control no quedó activo");
    });

    await test("menu: salir de una pantalla sin editar no avisa", async () => {
      await abrir("estado", true);
      await clic($("#nav a[href='#dispositivos']"));
      await until(() => $("#app").dataset.pantalla === "dispositivos" && !$(".cargando"), "que el menú lleve a Equipos");
      await sleep(120);
      assert(location.hash === "#dispositivos" && !$(".aviso-salida"), "salir sin editar mostró el aviso: " + location.hash);
    });

    await test("menu: con cambios sin guardar en Ambiente, el menú pide confirmación; Seguir editando se queda y Descartar sale", async () => {
      await abrir("controladores", true);
      const nombre = campo(control("hr"), "Nombre (opcional)");
      assert(nombre, "falta el campo Nombre (opcional) del ambiente hr");
      await escribir(nombre, nombre.value + " prueba");
      await clic($("#nav a[href='#fases']"));
      await sleep(150);
      const salida = $(".aviso-salida");
      assert(location.hash === "#control/ambiente" && salida && /Hay cambios sin guardar en Ambiente/.test(salida.innerText), "el menú no frenó la salida: " + location.hash);
      await clic(botonSalida("Seguir editando"));
      assert(!$(".aviso-salida") && location.hash === "#control/ambiente", "Seguir editando no se quedó en Ambiente");
      await clic($("#nav a[href='#fases']"));
      await sleep(150);
      await clic(botonSalida("Descartar y salir"));
      await until(() => location.hash === "#fases" && $("#app").dataset.pantalla === "fases", "que Descartar lleve a Fases");
      assert(!$(".aviso-salida"), "Descartar dejó el aviso en pantalla");
    });
  }
