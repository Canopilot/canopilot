// Si /devices no responde, un ON genérico prendería riego o CO₂ sin saberlo. Una lista vacía de verdad no es lo mismo.
await test("estado: sin la lista de equipos no ofrece controles genericos", async () => {
    const fx = JSON.parse(JSON.stringify(await get("state")));
    fx.outputs = [{key: "riego1/zona1", on: false, observed: false, manual: false, owner: "", cause: ""}];
    const fetchPrevio = window.fetch;
    const responder = (status, body) => Promise.resolve(new Response(JSON.stringify(body), {status, headers: {"Content-Type": "application/json"}}));
    window.fetch = (u) => {
      const url = String(u);
      if (url.endsWith("/cp/api/state")) return responder(200, fx);
      if (url.endsWith("/cp/api/devices")) return responder(500, {error: "no"});
      return fetchPrevio(u);
    };
    try {
      await abrir("estado", true);
      const nota = await until(() => $("[data-sin-equipos]"), "el aviso de equipos caidos");
      assert(nota.textContent.includes("no muestro controles"), "dijo: " + nota.textContent);
      assert(!$(".manual"), "ofrecio controles igual");
    } finally {
      window.fetch = fetchPrevio;
    }
});

await test("estado: una lista de equipos vacia sigue mostrando controles", async () => {
    const fx = JSON.parse(JSON.stringify(await get("state")));
    fx.outputs = [{key: "riego1/zona1", on: false, observed: false, manual: false, owner: "", cause: ""}];
    const fetchPrevio = window.fetch;
    const responder = (status, body) => Promise.resolve(new Response(JSON.stringify(body), {status, headers: {"Content-Type": "application/json"}}));
    window.fetch = (u) => {
      const url = String(u);
      if (url.endsWith("/cp/api/state")) return responder(200, fx);
      if (url.endsWith("/cp/api/devices")) return responder(200, {devices: []});
      return fetchPrevio(u);
    };
    try {
      await abrir("estado", true);
      await until(() => $(".manual"), "una sala sin equipos se quedo sin controles");
      assert(!$("[data-sin-equipos]"), "trato la lista vacia como un pedido caido");
    } finally {
      window.fetch = fetchPrevio;
    }
});
