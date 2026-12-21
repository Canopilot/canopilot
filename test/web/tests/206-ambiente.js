  // Del objetivo de Fases al ambiente que regula. En Estado la píldora dice cuán cerca
  // está del objetivo y el ⚠ de control dice, aparte, si el ambiente de verdad regula: el motivo concreto y la ruta para
  // arreglarlo. Control dice lo mismo. Qué salidas toma de verdad cada ambiente lo publica el master en /state (`takes`).
  // El offset de hoja está siempre en Medición: lo usan los ambientes de VPD, las reglas, los objetivos y la hoja mojada.
  const p6Devices = (rol = "deshumidificador") => ({devices: [
    {id: "clima-p6", label: "Clima de la sala", status: "confirmed", room: "Sala", driver: "esphome", kind: "clima", host: "127.0.0.1", port: 9310,
      seen: ["sensor/T", "sensor/H"], settings: [], silent: false, alive: true,
      links: [{entity: "sensor/T", key: "clima-p6/sht3x_44/temp", role: ""}, {entity: "sensor/H", key: "clima-p6/sht3x_44/rh", role: ""}]},
    {id: "pot-p6", label: "Potencia", status: "confirmed", room: "Sala", driver: "esphome", kind: "potencia", host: "127.0.0.1", port: 9312,
      seen: ["switch/Salida 2"], settings: [], silent: false, alive: true,
      links: rol ? [{entity: "switch/Salida 2", key: "pot-p6/salida_2", role: rol}] : []}]});
  const p6Ambiente = (extra = {}) => ({controllers: [{id: "hr", name: "Humedad", variable: "rh", enabled: true, band: 6,
    source: {op: "single", points: ["clima-p6/sht3x_44"]}, targets: [], outputs: [{role: "deshumidificador", direction: "lowers"}], pulse_s: 5, wait_s: 120, ...extra}]});
  const p6Estado = ({manual = false, why = "in_band", salida = true, takes = {deshumidificador: salida ? ["pot-p6/salida_2"] : []}} = {}) => (fx) => {
    fx.sensors = [{key: "clima-p6/sht3x_44/temp", value: 24, age_s: 3}, {key: "clima-p6/sht3x_44/rh", value: 60, age_s: 3}];
    fx.controllers = [{id: "hr", variable: "rh", active: why !== "disabled", why, no_data: why === "no_data", value: why === "no_data" ? null : 60, target: 60, takes}];
    fx.outputs = salida ? [{key: "pot-p6/salida_2", on: false, observed: false, command: {on: false}, manual, owner: manual ? "manual" : "controller",
      cause: manual ? "" : "controlador:hr"}] : [];
  };
  // Abre el ⚠ de control de la humedad y devuelve su texto y su acción (sin tocarla).
  const p6Aviso = async () => {
    const m = await until(() => $(".metric.rh"), "la tarjeta de humedad");
    const b = $(".control-no-efectivo", m);
    if (!b) return {m, texto: "", ir: null};
    b.click();
    await sleep(30);
    const motivo = $(".motivo-alerta", m);
    return {m, texto: motivo?.textContent || "", ir: motivo ? $("button", motivo) : null};
  };
  const p6Destino = async (ir) => {
    const antes = location.hash;
    ir.click();
    await sleep(60);
    const destino = location.hash;
    location.hash = antes;
    await sleep(120);
    return decodeURIComponent(destino);
  };

  await test("con la salida en manual Estado sigue diciendo «En objetivo» y aparte avisa que no regula, con la salida y la ruta", () =>
    conEstado(p6Estado({manual: true}), async () => {
      const {m, texto, ir} = await p6Aviso();
      assert(/En objetivo/.test(m.textContent), "la cercanía al objetivo desapareció: " + m.textContent);
      assert(/en manual/.test(texto) && /no regula/.test(texto), "el ⚠ no dice que la salida está en manual y no regula: «" + texto + "»");
      assert(ir && /Ver la salida/.test(ir.textContent), "el ⚠ no lleva a la salida");
      assert(await p6Destino(ir) === "#dispositivos?salida=pot-p6/salida_2", "el ⚠ no abre la salida en manual");
    }, "estado", {devices: p6Devices(), controllers: p6Ambiente()}));

  await test("el ambiente que regula no lleva ⚠ de control", () =>
    conEstado(p6Estado(), async () => {
      const m = await until(() => $(".metric.rh"), "la tarjeta de humedad");
      assert(!$(".control-no-efectivo", m) && !$(".sin-control", m), "un ambiente efectivo muestra un ⚠ de control: " + m.innerHTML.slice(0, 300));
    }, "estado", {devices: p6Devices(), controllers: p6Ambiente()}));

  await test("sin salida para la función, ambiente apagado o sin lectura, el ⚠ dice cuál y lleva a arreglarlo", async () => {
    await conEstado(p6Estado({salida: false}), async () => {
      const {texto, ir} = await p6Aviso();
      assert(/Sin salida Deshumidificador/.test(texto), "no dice qué función no tiene salida: «" + texto + "»");
      assert(ir && await p6Destino(ir) === "#dispositivos", "no lleva a asignarla en Equipos");
    }, "estado", {devices: p6Devices(null), controllers: p6Ambiente()});
    await conEstado(p6Estado({why: "disabled"}), async () => {
      const {texto, ir} = await p6Aviso();
      assert(/Ambiente apagado/.test(texto), "no dice que el ambiente está apagado: «" + texto + "»");
      assert(ir && await p6Destino(ir) === "#control/ambiente/hr", "no abre el ambiente apagado");
    }, "estado", {devices: p6Devices(), controllers: p6Ambiente({enabled: false})});
    await conEstado(p6Estado({why: "no_data"}), async () => {
      const {texto, ir} = await p6Aviso();
      assert(/Sin lectura de /.test(texto), "no dice que la fuente no tiene lectura: «" + texto + "»");
      assert(ir && await p6Destino(ir) === "#dispositivos/clima-p6", "no lleva al equipo de la fuente");
    }, "estado", {devices: p6Devices(), controllers: p6Ambiente()});
  });

  await test("en Control el ambiente nombra la salida en manual y lleva a ella", () =>
    conEstado(p6Estado({manual: true}), async () => {
      const card = await until(() => $('[data-control="hr"]'), "la tarjeta del ambiente");
      const linea = await until(() => $("[data-salida-manual]", card), "la línea de la salida en manual");
      assert(/en manual/.test(linea.textContent) && /no la maneja/.test(linea.textContent), "no dice que el ambiente no maneja la salida en manual: " + linea.textContent);
      const ir = linea.nextElementSibling;
      assert(ir?.tagName === "A" && decodeURIComponent(ir.getAttribute("href")) === "#dispositivos?salida=pot-p6/salida_2", "no lleva a la salida en manual");
    }, "controladores", {devices: p6Devices(), controllers: p6Ambiente()}));

  // «Offset de hoja» lo usan las reglas, los objetivos de fase y la hoja mojada, no sólo un
  // ambiente de VPD: se ve siempre. Borrarlo para escribir otro valor no lo esconde ni termina guardando 0.
  // La sala se responde acá: GET con el offset pedido, POST capturado (el master no cambia).
  const p6Sala = async (offset, fn) => {
    const f0 = window.fetch, enviados = [];
    window.fetch = async (u, o) => {
      if (!String(u).endsWith("/cp/api/room")) return f0(u, o);
      if (o?.method === "POST") { enviados.push(JSON.parse(o.body)); return new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}}); }
      const r = await f0(u, o);
      return new Response(JSON.stringify({...(await r.json()), leaf_offset: offset}), {status: 200});
    };
    try { await fn(enviados); } finally { window.fetch = f0; }
  };

  await test("el offset de hoja está siempre en Medición, también sin ambiente de VPD", () =>
    p6Sala(0, () => conEstado(p6Estado(), async () => {
      const hoja = await until(() => $("[data-offset-hoja]"), "la tarjeta de medición");
      assert(visible(hoja), "sin ambiente de VPD el offset de hoja no se ofrece, y lo usan reglas, objetivos y hoja mojada");
    }, "controladores", {devices: p6Devices(), controllers: p6Ambiente()})));

  await test("borrar el offset de hoja para escribir otro no lo esconde ni guarda 0", () =>
    p6Sala(-1.5, (enviados) => conEstado(p6Estado(), async () => {
      const hoja = await until(() => $("[data-offset-hoja]"), "la tarjeta de medición");
      const offset = campo(hoja, "Offset de hoja °C");
      await escribir(offset, "");
      assert(visible(hoja), "al borrar el offset la tarjeta se esconde y el validador deja de verlo");
      const guardar = guardarPantalla();
      assert(guardar && guardar.disabled, "con el offset vacío la barra deja guardar (mandaría 0)");
      await escribir(offset, -2);
      assert(visible(guardar) && !guardar.disabled, "con -2 la barra no deja guardar");
      await clic(guardar);
      await until(() => enviados.length === 1, "el guardado de la sala");
      assert(enviados[0].leaf_offset === -2, "no guardó el offset escrito: " + JSON.stringify(enviados[0]));
    }, "controladores", {devices: p6Devices(), controllers: p6Ambiente()})));

  // Con el corte puesto puede haber alguien en las lámparas: guardar el offset con la pantalla abierta de antes no lo suelta.
  await test("guardar el offset de hoja no suelta el corte de la alimentación puesto después de abrir la pantalla", async () => {
    const antes = await get("room"), nuevo = antes.leaf_offset === -1 ? -2 : -1, f0 = window.fetch, enviados = [];
    window.fetch = (u, o) => {
      if (String(u).endsWith("/cp/api/room") && o?.method === "POST") enviados.push(JSON.parse(o.body));
      return f0(u, o);
    };
    try {
      await abrir("controladores");
      const offset = campo($("[data-offset-hoja]"), "Offset de hoja °C");
      const {id, on_lux, off_lux} = antes, r = await post("room", {id, light_mode: "sensor", on_lux, off_lux, light_maintenance: true});
      assert(r.ok, "el otro celular no pudo cortar: " + r.error);
      enviados.length = 0;
      await escribir(offset, nuevo);
      await clic(guardarPantalla());
      await until(() => enviados.length === 1 && !pendiente?.(), "el guardado del offset");
      const ahora = await get("room");
      assert(ahora.light_maintenance === true, "guardar el offset repuso la alimentación cortada");
      assert(ahora.light_mode === "sensor", "guardar el offset volvió atrás el modo de luces");
      assert(ahora.leaf_offset === nuevo, "no guardó el offset: " + ahora.leaf_offset);
      assert(Object.keys(enviados[0]).sort().join() === "id,leaf_offset,light_mode,off_lux,on_lux", "reenvió más que lo suyo: " + Object.keys(enviados[0]).join());
    } finally {
      window.fetch = f0; pendiente = null;
      await post("room", {...antes, leaf_offset: antes.leaf_offset ?? 0});
    }
  });

  await test("guardar un ambiente conserva a qué salidas de la función está limitado, y cambiar la función las suelta", async () => {
    const f0 = window.fetch, enviados = [];
    const limitado = p6Ambiente({outputs: [{role: "deshumidificador", direction: "lowers", keys: ["pot-p6/salida_2"]}]});
    await conEstado(p6Estado(), async () => {
      const f1 = window.fetch;
      window.fetch = (u, o) => {
        if (!String(u).endsWith("/cp/api/controllers") || o?.method !== "POST") return f1(u, o);
        enviados.push(JSON.parse(o.body));
        return Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}}));
      };
      try {
        const card = await until(() => $('[data-control="hr"]'), "la tarjeta del ambiente");
        await escribir(campo(card, "Banda total (puntos)"), 7);
        await clic(guardarPantalla());
        await until(() => enviados.length === 1, "el guardado del ambiente");
        const salida = enviados[0].controllers[0].outputs[0];
        assert(salida.role === "deshumidificador" && salida.keys?.join() === "pot-p6/salida_2", "el ambiente pasó a manejar todas las del rol: " + JSON.stringify(salida));
        await until(() => !pendiente?.(), "la pantalla guardada");
        const otra = await until(() => $('[data-control="hr"]'), "la tarjeta del ambiente");
        await elegir(campo(otra, "Función"), "humidificador");
        await clic(guardarPantalla());
        await until(() => enviados.length === 2, "el guardado con otra función");
        const nueva = enviados[1].controllers[0].outputs[0];
        assert(nueva.role === "humidificador" && !("keys" in nueva), "reenvió las salidas de la función anterior: " + JSON.stringify(nueva));
      } finally { window.fetch = f1; }
    }, "controladores", {devices: p6Devices(), controllers: limitado});
    assert(window.fetch === f0, "el fetch quedó cambiado");
  });

  // El ⚠ nombra la fuente igual que el resto de Estado: con A/B de dos Clima, «Sensor A (equipo)».
  await test("sin lectura, el ⚠ nombra el sensor con su equipo cuando hay A/B de dos Clima", () => {
    const climas = ["clima-p6", "clima-p6b"], puntos = ["sht3x_44", "sht3x_45"];
    const clima = (id) => ({id, label: id === "clima-p6" ? "Clima canopia" : "Clima entrada", status: "confirmed", room: "Sala", driver: "esphome", kind: "clima",
      host: "127.0.0.1", port: 9310, seen: [], settings: [], silent: false, alive: true,
      links: puntos.flatMap((p) => ["temp", "rh"].map((v) => ({entity: "sensor/" + p + " " + v, key: id + "/" + p + "/" + v, role: ""})))});
    return conEstado((fx) => {
      p6Estado({why: "no_data"})(fx);
      fx.room = "Sala";
      fx.sensors = climas.flatMap((d) => puntos.flatMap((p, i) => [{key: d + "/" + p + "/temp", value: 24 + i, age_s: 3}, {key: d + "/" + p + "/rh", value: 60 + i, age_s: 3}]));
      fx.point_slots = Object.fromEntries(climas.flatMap((d) => [[d + "/sht3x_44", {device: d, slot: "A"}], [d + "/sht3x_45", {device: d, slot: "B"}]]));
    }, async () => {
      const {texto} = await p6Aviso();
      assert(/Sin lectura de Sensor A \(Clima canopia\)/.test(texto), "el ⚠ no dice de qué equipo es el Sensor A: «" + texto + "»");
    }, "estado", {devices: {devices: [...climas.map(clima), p6Devices().devices[1]]}, controllers: p6Ambiente()});
  });

  // Qué salidas regula de verdad el ambiente lo dice el master (`takes`). Con otra salida del rol
  // regulando, o con la que está en manual fuera de su lista, el manual no corta el control: ni Estado ni Control avisan.
  const p6Dos = {devices: [p6Devices().devices[0], {...p6Devices().devices[1], seen: ["switch/Salida 2", "switch/Salida 3"],
    links: [{entity: "switch/Salida 2", key: "pot-p6/salida_2", role: "deshumidificador"}, {entity: "switch/Salida 3", key: "pot-p6/salida_3", role: "deshumidificador"}]}]};
  const p6DosSalidas = (takes) => (fx) => {
    p6Estado({manual: true, takes})(fx);
    fx.outputs.push({key: "pot-p6/salida_3", on: false, observed: false, command: {on: false}, manual: false, owner: "controller", cause: "controlador:hr"});
  };
  await test("con otra salida del rol regulando, o con la manual fuera del ambiente, no avisa que no regula", async () => {
    for (const takes of [{deshumidificador: ["pot-p6/salida_2", "pot-p6/salida_3"]}, {deshumidificador: ["pot-p6/salida_3"]}]) {
      await conEstado(p6DosSalidas(takes), async () => {
        const m = await until(() => $(".metric.rh"), "la tarjeta de humedad");
        assert(!$(".control-no-efectivo", m), "Estado dice que no regula aunque " + takes.deshumidificador.join(" y ") + " regula");
      }, "estado", {devices: p6Dos, controllers: p6Ambiente()});
      await conEstado(p6DosSalidas(takes), async () => {
        const card = await until(() => $('[data-control="hr"]'), "la tarjeta del ambiente");
        await sleep(100);
        assert(!$("[data-salida-manual]", card), "Control dice que el ambiente no maneja la salida aunque " + takes.deshumidificador.join(" y ") + " regula");
      }, "controladores", {devices: p6Dos, controllers: p6Ambiente()});
    }
  });

  // Si /devices no contesta en la primera carga, no aparece «Sin salida»: lo que toma el ambiente
  // viene en /state, no de la lista de equipos.
  await test("sin lista de equipos en la primera carga Estado no avisa «Sin salida»", async () => {
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/devices") && !o?.method
      ? Promise.resolve(new Response('{"error":"caído"}', {status: 503, headers: {"Content-Type": "application/json"}})) : f0(u, o);
    try {
      await conEstado(p6Estado(), async () => {
        const m = await until(() => $(".metric.rh"), "la tarjeta de humedad");
        assert(!$(".control-no-efectivo", m), "sin la lista de equipos avisa un control no efectivo: " + m.textContent);
      }, "estado", {controllers: p6Ambiente()});
    } finally { window.fetch = f0; }
  });
