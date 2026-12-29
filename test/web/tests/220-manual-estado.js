  // El manual de una salida es para siempre por defecto;
  // Se muestra el manual en Estado (dueño, plazo si lo hay) y «Volver a automático».
  // Cada caso arma un master aislado (API simulada): nada de esto toca el master del arnés.
  const p5Texto = (el) => (el?.innerText || el?.textContent || "").replace(/\s+/g, " ").trim();
  const P5_KEY = "pot-cinco/salida_2";
  const p5Cuarto = async (salida, fn) => {
    const state = JSON.parse(JSON.stringify(await get("state")));
    Object.assign(state, {room: "Sala", sensors: [], outputs: [salida], controllers: [], devices: {silent: []}, shortcut: null});
    const equipo = {id: "pot-cinco", status: "confirmed", room: "Sala", driver: "esphome", kind: "potencia", host: "127.0.0.1", port: 9312,
      seen: ["switch/Salida 2"], links: [{entity: "switch/Salida 2", key: P5_KEY, role: "extractor", label: "Extractor"}], settings: [], silent: false, last_seen_age_s: 2};
    const datos = {state, devices: {devices: [equipo]}, controllers: {controllers: []}, virtuals: {virtuals: []}, shortcuts: {shortcuts: []},
      rules: {rules: []}, alerts: {active: [], history: []}};
    const enviados = [], f0 = window.fetch, pantalla = {views: []};
    const responder = (body) => Promise.resolve(new Response(JSON.stringify(body), {status: 200}));
    window.fetch = (url, o) => {
      const ruta = new URL(url, location.href).pathname.replace(/^\/cp\/api\//, "");
      if (ruta === "views") {
        if (o?.method === "POST") { Object.assign(pantalla, JSON.parse(o.body)); return responder({}); }
        return responder(pantalla);
      }
      if (o?.method === "POST") { enviados.push({ruta, body: JSON.parse(o.body || "{}")}); return responder({}); }
      if (Object.hasOwn(datos, ruta)) return responder(datos[ruta]);
      return f0(url, o);
    };
    try { await fn(enviados); } finally { window.fetch = f0; }
  };
  const p5Manual = (extra) => ({key: P5_KEY, on: false, observed: false, manual: true, owner: "manual", cause: "", since_s: 60,
    manual_cmd: {on: false}, effective_command: {on: false}, command: {on: false}, reported: {on: false, on_age_s: 3}, ...extra});

  await test("un manual sin plazo queda a la vista en Estado, sin inventar plazo, con «Volver a automático» aunque se haya mandado a «Más salidas»", async () => {
    await p5Cuarto(p5Manual({manual_remaining_s: null}), async (enviados) => {
      // «Mandar a Más salidas» con todas: una lista vacía es una elección.
      escribirPreferencias("Sala", {...leerPreferencias("Sala"), salidasVista: []});
      try {
        await abrir("estado", true);
        const fila = $(`#app details.salida[data-key="${P5_KEY}"]`);
        assert(fila, "no está la fila de la salida manual");
        assert(fila.closest(".salidas-atencion"), "el manual quedó escondido en «Más salidas»");
        // La fila dice quién la maneja en su línea de abajo («a mano») y con la marca de mano; la pastilla dice Apagado.
        assert(/a mano/.test(p5Texto($(".salida-sub", fila))) && $("summary .salida-aviso[aria-label='Manual']", fila), "la fila no dice quién la maneja: " + p5Texto($("summary", fila)));
        const linea = $(`#app [data-salida-manual="${P5_KEY}"]`);
        assert(linea && visible(linea), "con la fila cerrada no se ve la línea del manual");
        assert(!/quedan|sin vencimiento/i.test(p5Texto(linea)), "un manual sin plazo no lleva plazo: " + p5Texto(linea));
        const volver = [...linea.querySelectorAll("button")].find((b) => /^Volver a automático$/.test(b.textContent.trim()));
        assert(volver && visible(volver), "falta «Volver a automático» a la vista");
        assert(!$(`#app [data-key="${P5_KEY}"]`).closest("div").querySelector("[data-mover-salida]"), "un manual no se puede mandar a «Más salidas»");
        volver.click();
        await until(() => enviados.some((e) => e.ruta === "auto" && e.body.output === P5_KEY), "el pedido de automático");
      } finally { escribirPreferencias("Sala", {...leerPreferencias("Sala"), salidasVista: undefined}); }
    });
  });

  await test("un manual con plazo dice cuánto queda sin abrir la fila", async () => {
    await p5Cuarto(p5Manual({manual_remaining_s: 600}), async () => {
      await abrir("estado", true);
      const linea = $(`#app [data-salida-manual="${P5_KEY}"]`);
      assert(linea && visible(linea), "con la fila cerrada no se ve la línea del manual");
      assert(/^Quedan 10\s?min/.test(p5Texto(linea)), "no dice cuánto queda: " + p5Texto(linea));
      assert([...linea.querySelectorAll("button")].some((b) => /^Volver a automático$/.test(b.textContent.trim()) && visible(b)), "falta «Volver a automático»");
    });
  });
