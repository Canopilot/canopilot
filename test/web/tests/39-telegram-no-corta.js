// Un GET de Telegram que falla después de guardar Avisos no puede tragarse Acceso.
await test("ajustes: si Telegram no responde, el resto del guardado sigue", async () => {
    const pedidos = [], recargas = window.__recargasParaEntrar;
    const fetchPrevio = window.fetch;
    await abrir("ajustes");
    window.fetch = (u, o) => {
      const url = String(u);
      const esLecturaTg = url.endsWith("/cp/api/" + "tele" + "gram") && !(o && o.method && o.method !== "GET");
      if (esLecturaTg)
        return Promise.resolve(new Response(JSON.stringify({error: "no"}), {status: 500, headers: {"Content-Type": "application/json"}}));
      if (o && o.method === "POST" && url.endsWith("/cp/api/settings")) {
        pedidos.push(JSON.parse(o.body));
        return Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      return fetchPrevio(u, o);
    };
    try {
      const tope = $("[data-campo=co2_max_ppm]");
      assert(tope, "falta el tope de CO2");
      await escribir(tope, tope.value === "1500" ? "1501" : "1500");
      const clave = $("[data-campo=web_password_enabled]");
      assert(clave, "falta la contraseña de acceso");
      clave.click();
      await sleep(40);
      await until(() => guardarPantalla() && !guardarPantalla().disabled, "la barra de ajustes");
      await clic(guardarPantalla());
      await until(() => pedidos.some((cuerpo) => Object.prototype.hasOwnProperty.call(cuerpo, "web_password_enabled")), "no guardo el acceso: " + JSON.stringify(pedidos));
      assert(pedidos.some((cuerpo) => Object.prototype.hasOwnProperty.call(cuerpo, "co2_max_ppm")), "no guardo los avisos");
      const estado = $("[data-estado-telegram]");
      assert(estado && estado.textContent.includes("No pude leer Telegram"), "no dijo que Telegram fallo: " + (estado && estado.textContent));
      // Pedir la clave cuando no se pedía termina recargando la página una vez, para que el navegador la pida.
      await until(() => $$(".toast").some((cartel) => cartel.textContent === "Listo. El navegador te va a pedir la clave"), "no confirmo el guardado");
      assert(window.__recargasParaEntrar === recargas + 1, "no recargó para entrar con la clave");
    } finally {
      window.fetch = fetchPrevio;
    }
});
