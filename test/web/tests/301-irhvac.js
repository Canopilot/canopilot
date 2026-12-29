  // El IRHVAC de un Tasmota IR se maneja en la página Aire; la marca se elige ahí.
  await test("la página Aire pide la marca de la lista del master y la guarda", () => {
    const sinMarca = (fx) => {
      Object.assign(fx.aire, {output: "potencia/aire", device: "potencia", mode: "fixed", idle: "", setpoint: 24,
        equipment: {device: "potencia", via: "irhvac", assistant: false, configured: false, assumed: true, min_c: 18, max_c: 28, step_c: 1}});
    };
    return conEstado(sinMarca, async () => {
      const anterior = window.fetch, llamadas = [];
      window.fetch = (url, o) => {
        const ruta = String(url).split("/cp/api/")[1];
        if (ruta === "aire/vendors") return Promise.resolve(new Response(JSON.stringify({vendors: ["GREE", "MIDEA"]})));
        if (o?.method !== "POST" || ruta !== "aire/equipment") return anterior(url, o);
        llamadas.push(JSON.parse(o.body));
        return Promise.resolve(new Response("{\"ok\":true}"));
      };
      try {
        await abrir("aire");
        assert($("#app").textContent.includes("Elegir la marca del aire"), "no pide la marca");
        const marca = $("[data-aire-marca]");
        await until(() => marca && marca.options.length === 3, "las marcas del master");
        assert(visible(marca), "el select de marca no se ve");
        marca.value = "MIDEA";
        marca.dispatchEvent(new Event("change", {bubbles: true}));
        await sleep(30);
        await clic($("[data-aire-accion=marca]"));
        await until(() => llamadas.length > 0, "el pedido a aire/equipment");
        assert(llamadas[0].device === "potencia" && llamadas[0].protocol === "MIDEA", "pedido distinto: " + JSON.stringify(llamadas[0]));
        assert(!$("[data-aire-accion=cambiar]") || !visible($("[data-aire-accion=cambiar]")), "ofrece el asistente del nodo Aire");
      } finally { window.fetch = anterior; }
    }, "aire");
  });
