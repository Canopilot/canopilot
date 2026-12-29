  // ---- alta de un equipo por un solo camino, con nombres de cultivo ----
  // Catálogo simulado: GET devices devuelve la lista y las sondas; probe/add/remove/confirm la cambian como el master.
  // probe (alta normal): con lista.contestar el equipo entra como nuevo y la sonda dice «ok»; si no, la sonda
  // sigue «probing» (como una IP muerta hasta que vence) y no entra nada. add es «Agregar sin contacto». lista.resultado
  // («other», «different», «error») fuerza ese final de la sonda, sin mudar ni agregar nada.
  const a80Mock = async (ruta, lista, fn) => {
    const f0 = window.fetch, envios = [], sondas = [], espera0 = ALTA_ESPERA_MS;
    const resp = (data) => Promise.resolve(new Response(JSON.stringify(data), {status: 200, headers: {"Content-Type": "application/json"}}));
    const nuevo = (cuerpo) => ({id: cuerpo.id, name: cuerpo.id, label: cuerpo.label, host: cuerpo.host, port: cuerpo.port, driver: cuerpo.driver,
      status: "new", kind: "", user: "", auth: false, cp_node: false, seen: [], units: {}, links: [], settings: [],
      ...(lista.contestar ? {last_seen_age_s: 1, silent: false, contact: "responding"} : {last_seen_age_s: null, contact: "pending"})});
    window.fetch = (u, o = {}) => {
      const camino = new URL(String(u), location.origin).pathname;
      if (camino === "/cp/api/devices" && !o.method) return resp({devices: JSON.parse(JSON.stringify(lista)), probes: JSON.parse(JSON.stringify(sondas))});
      if (o.method === "POST" && camino.startsWith("/cp/api/devices/")) {
        const op = camino.slice(16), cuerpo = JSON.parse(o.body);
        envios.push([op, cuerpo]);
        if (op === "probe") {
          sondas.splice(0, sondas.length, ...sondas.filter((x) => x.host !== cuerpo.host || x.port !== cuerpo.port));
          // replace (Corregir dirección): si contesta, el master muda ese mismo equipo; no aparece uno nuevo.
          const mudar = cuerpo.replace && lista.contestar && !lista.resultado ? lista.find((x) => x.id === cuerpo.replace) : null;
          sondas.push({id: mudar ? mudar.id : cuerpo.id, host: cuerpo.host, port: cuerpo.port, driver: cuerpo.driver,
            state: lista.resultado || (lista.contestar ? "ok" : "probing"), age_s: 0, ...(cuerpo.replace ? {replace: cuerpo.replace} : {})});
          if (mudar) Object.assign(mudar, {host: cuerpo.host, port: cuerpo.port, driver: cuerpo.driver});
          else if (lista.contestar && !lista.resultado) lista.push(nuevo(cuerpo));
        }
        if (op === "add") lista.push(nuevo(cuerpo));
        if (op === "remove") lista.splice(lista.findIndex((x) => x.id === cuerpo.id), 1);
        if (op === "confirm") {
          const x = lista.find((y) => y.id === cuerpo.id);
          Object.assign(x, {id: cuerpo.new_id || cuerpo.id, label: cuerpo.label, kind: cuerpo.kind, status: "confirmed", links: cuerpo.links.map((l) => ({...l}))});
          delete x.values;
        }
        return resp({ok: true});
      }
      return f0(u, o);
    };
    try { await abrir(ruta); await fn(lista, envios); }
    finally { window.fetch = f0; ALTA_ESPERA_MS = espera0; pendiente = null; await abrir("dispositivos"); }
  };
  const a80Alta = () => $("#app details.alta-editor");
  const a80Agregar = (alta) => clic($$("button", alta).find((b) => b.textContent === "Agregar"));
  const a80Elegir = async (sel, v) => { sel.value = v; sel.dispatchEvent(new Event("change", {bubbles: true})); await sleep(30); };

  await test("alta: «Conectar el primer Clima» abre ESPHome como «clima1»; sin nombre no usa la IP", () => a80Mock("dispositivos?alta=clima", [], async (lista, envios) => {
    const alta = a80Alta();
    assert(alta && alta.open, "el alta pedida desde Estado no abrió");
    assert(campo(alta, "Tipo").value === "esphome", "no arrancó en ESPHome: " + campo(alta, "Tipo").value);
    const nombre = campo(alta, "Nombre");
    assert(nombre.value === "" && nombre.placeholder === "clima1", "el nombre sugerido no es clima1: " + nombre.placeholder);
    await escribir(campo(alta, "IP"), "127.0.0.9");
    lista.contestar = true;  // la tarjeta aparece sólo si el equipo contesta a la sonda
    await a80Agregar(alta);
    const pedido = envios.find(([op]) => op === "probe")?.[1];
    assert(pedido && pedido.id === "clima1" && pedido.label === "Clima 1" && pedido.host === "127.0.0.9" && pedido.driver === "esphome",
      "el alta no mandó clima1 / «Clima 1»: " + JSON.stringify(pedido));
    await until(() => tarjeta("clima1"), "la tarjeta del equipo nuevo");
    assert($("h2", tarjeta("clima1")).textContent === "Clima 1", "el equipo sin nombre no se ve «Clima 1»: " + $("h2", tarjeta("clima1")).textContent);
  }));

  await test("alta: sin equipos, el alta arranca en ESPHome", () => a80Mock("dispositivos", [], async () => {
    const alta = a80Alta();
    assert(campo(alta, "Tipo").value === "esphome" && campo(alta, "Nombre").placeholder === "equipo1",
      "sala vacía: " + campo(alta, "Tipo").value + " / " + campo(alta, "Nombre").placeholder);
  }));

  // lo escrito queda en el mismo formulario, con el Puerto marcado; se corrige ahí y se vuelve a probar.
  // Sin contacto no queda ninguna ficha, así que ya no hay quitar y volver a agregar.
  await test("alta: puerto mal se dice así, se corrige ahí y, al contestar, la tarjeta no queda «Sin contacto»", () => a80Mock("dispositivos", [], async (lista, envios) => {
    const alta = a80Alta(); alta.open = true;
    await escribir(campo(alta, "IP"), "127.0.0.9");
    await escribir(campo(alta, "Puerto"), "6053");
    await escribir(campo(alta, "Nombre"), "clima2");
    ALTA_ESPERA_MS = 0;
    await a80Agregar(alta);
    const aviso = $("[data-alta-estado]", alta);
    await until(() => /No responde en 127\.0\.0\.9:6053: revisar IP y puerto/.test(aviso.textContent), "el aviso de puerto: " + aviso.textContent);
    const puerto = campo(alta, "Puerto");
    assert(campo(alta, "IP").value === "127.0.0.9" && puerto.value === "6053" && campo(alta, "Nombre").value === "clima2", "IP, Puerto y Nombre no quedaron para corregir ahí");
    assert(puerto.getAttribute("aria-invalid") === "true", "el Puerto que no contestó no quedó marcado");
    assert(!lista.length, "el equipo que no contestó quedó en la lista");
    await escribir(puerto, "80");
    lista.contestar = true; ALTA_ESPERA_MS = 6000;
    await a80Agregar(alta);
    await until(() => /Conectado: 127\.0\.0\.9:80/.test(aviso.textContent), "que diga Conectado tras corregir: " + aviso.textContent, 9000);
    const sondas = envios.filter(([op]) => op === "probe").map(([, b]) => [b.id, b.label, b.port]);
    assert(JSON.stringify(sondas) === JSON.stringify([["clima2", "clima2", 6053], ["clima2", "clima2", 80]]), "no probó las dos direcciones con el mismo nombre: " + JSON.stringify(envios));
    assert(!envios.some(([op]) => op === "add" || op === "remove"), "el alta normal agregó o quitó fichas: " + JSON.stringify(envios));
    await until(() => tarjeta("clima2") && !/Sin contacto/.test($("summary", tarjeta("clima2")).textContent), "la tarjeta sigue «Sin contacto»");
  }));

  await test("alta: exige IP y puerto entero válido al agregar, agregar sin contacto y corregir", () => a80Mock("dispositivos", [], async (lista, envios) => {
    const alta = a80Alta(); alta.open = true;
    const limpiarToast = () => $$(".toast").forEach((t) => t.remove());
    const avisoIP = () => $$(".toast").some((t) => /IPv4|Falta la IP/.test(t.textContent));
    const avisoPuerto = () => $$(".toast").some((t) => /puerto tiene que ser un entero/.test(t.textContent));
    const puertosInvalidos = ["", "0", "-1", "1.5", "65536"];
    const probarPuertos = async (host, puerto, accion, ruta, enviosEsperados) => {
      for (const valor of puertosInvalidos) {
        await escribir(host, "127.0.0.10");
        await escribir(puerto, valor);
        limpiarToast();
        await accion();
        assert(avisoPuerto(), ruta + ": no avisó por el puerto «" + valor + "»");
        assert(envios.length === enviosEsperados, ruta + ": envió una operación con el puerto «" + valor + "»");
      }
    };

    await escribir(campo(alta, "IP"), "");
    await a80Agregar(alta);
    assert(avisoIP() && !$("[data-alta-ip-aviso]", alta).hidden, "el alta permitió una IP vacía o no mostró el aviso junto al campo");
    assert(envios.length === 0, "mandó el alta con la IP vacía");
    await probarPuertos(campo(alta, "IP"), campo(alta, "Puerto"), () => a80Agregar(alta), "alta", 0);

    // el reintento es el mismo formulario (ya probado arriba). «Agregar sin contacto» exige lo mismo y
    // deja la ficha pendiente que después se corrige.
    $("details.alta-sin-contacto", alta).open = true;
    const sinContacto = () => clic($$("button", alta).find((b) => b.textContent === "Agregar sin contacto"));
    await escribir(campo(alta, "IP"), "");
    limpiarToast();
    await sinContacto();
    assert(avisoIP() && envios.length === 0, "«Agregar sin contacto» permitió una IP vacía");
    await probarPuertos(campo(alta, "IP"), campo(alta, "Puerto"), sinContacto, "sin contacto", 0);
    await escribir(campo(alta, "IP"), "127.0.0.9");
    await escribir(campo(alta, "Puerto"), "6053");
    limpiarToast();
    await sinContacto();
    await until(() => tarjeta("equipo1"), "la ficha preparada sin contacto");
    assert(envios.length === 1, "no llegó a crear el equipo de prueba");

    const corregir = await until(() => $$("#app button").find((b) => b.textContent === "Corregir dirección"), "el botón Corregir dirección");
    await clic(corregir);
    const botonCorregir = await until(() => $$("#app button").find((b) => b.textContent === "Probar y cambiar dirección"), "el botón para probar la dirección nueva");
    await escribir(campo(alta, "IP"), "");
    limpiarToast();
    await clic(botonCorregir);
    assert(avisoIP() && envios.length === 1, "la corrección permitió una IP vacía");
    await probarPuertos(campo(alta, "IP"), campo(alta, "Puerto"), () => clic(botonCorregir), "corrección", 1);
  }));

  const a80Clima = () => ({id: "cp-clima-a80", name: "cp-clima-a80", label: "", host: "192.0.2.80", port: 80, driver: "esphome", status: "new",
    kind: "clima", user: "", auth: false, cp_node: true, silent: false, last_seen_age_s: 2,
    seen: ["sensor/Temperatura clima_sht3x_44", "sensor/Humedad clima_sht3x_44", "sensor/Luz clima_bh1750_23"],
    units: {"sensor/Temperatura clima_sht3x_44": "°C", "sensor/Humedad clima_sht3x_44": "%", "sensor/Luz clima_bh1750_23": "lx"},
    values: {"sensor/Temperatura clima_sht3x_44": 24.5, "sensor/Humedad clima_sht3x_44": 61, "sensor/Luz clima_bh1750_23": 1200},
    links: [], settings: []});

  await test("alta: un solo «Registrar», Usar/No usar según su estado, valor vivo, «No usar» respetado y pausa recién después", () => a80Mock("dispositivos", [a80Clima()], async (lista, envios) => {
    const card = tarjeta("cp-clima-a80");
    const filaDe = (e) => $(`[data-capacidad="${e}"]`, card);
    const luz = filaDe("sensor/Luz clima_bh1750_23"), temp = filaDe("sensor/Temperatura clima_sht3x_44");
    assert(/24,5\s°C/.test($("[data-valor]", temp).textContent), "la temperatura no muestra su valor vivo: " + $("[data-valor]", temp).textContent);
    assert($("[data-usar-texto]", luz).textContent === "Usar" && $("[data-usar]", luz).checked, "la luz propuesta no dice Usar");
    const registrar = $("[data-registrar]", card);
    assert(registrar && registrar.textContent === "Registrar las 3 marcadas", "el botón no cuenta las marcadas: " + (registrar && registrar.textContent));
    const otros = $$("button", card).filter((b) => b !== registrar && /^(Dar de alta|Registrar)/.test(b.textContent) && b.checkVisibility());
    assert(!otros.length, "hay más de un botón de alta: " + otros.map((b) => b.textContent).join(" | "));
    const pausaAntes = $("[data-pausa]", card);
    assert(!pausaAntes || !pausaAntes.checkVisibility(), "«Pausar avisos» aparece antes del alta");
    await clic($("[data-usar]", luz));
    assert($("[data-usar-texto]", luz).textContent === "No usar" && !luz.dataset.clave, "destildar no dice No usar");
    assert(registrar.textContent === "Registrar las 2 marcadas", "el conteo no bajó: " + registrar.textContent);
    await clic(registrar);
    await until(() => envios.some(([op]) => op === "confirm"), "el confirm");
    const cuerpo = envios.find(([op]) => op === "confirm")[1];
    assert(Array.isArray(cuerpo.unused) && cuerpo.unused.includes("sensor/Luz clima_bh1750_23"), "el confirm no manda la luz como No usar: " + JSON.stringify(cuerpo.unused));
    assert(!cuerpo.links.some((l) => l.entity === "sensor/Luz clima_bh1750_23"), "la luz No usar se enlazó igual");
    const nuevoId = cuerpo.new_id || cuerpo.id;
    await until(() => tarjeta(nuevoId) && tarjeta(nuevoId).dataset.deviceId === nuevoId && !$("[data-registrar]", tarjeta(nuevoId)), "la tarjeta confirmada");
    tarjeta(nuevoId).open = true;
    const pausaDespues = $("[data-pausa]", tarjeta(nuevoId)), mas = pausaDespues?.closest("details.mas-equipo");
    if (mas) mas.open = true;
    assert(pausaDespues && pausaDespues.checkVisibility(), "tras el alta no aparece «Pausar avisos»");
  }));

  await test("equipos: el sondeo agrega el equipo nuevo sin pedir un refresco", () => a80Mock("dispositivos", [a80Clima()], async (lista) => {
    assert($("[data-actualizar-lista]"), "falta «Actualizar lista» en el encabezado (regla H: el botón existe siempre)");
    $$("#app details.editar-equipo").forEach((d) => { d.open = false; });
    lista.push({...a80Clima(), id: "cp-clima-b80", name: "cp-clima-b80", host: "192.0.2.81"});
    await until(() => tarjeta("cp-clima-b80"), "el nodo nuevo por sondeo");
  }));

  await test("equipos: «Quitar equipo» en el pie, con impacto, confirmación con su nombre y aviso", () => a80Mock("dispositivos",
    [{id: "carpa1", name: "carpa1", label: "Carpa", host: "192.0.2.82", port: 80, driver: "tasmota", status: "confirmed", kind: "potencia", user: "", auth: false,
      cp_node: false, silent: false, last_seen_age_s: 3, seen: ["POWER"], units: {}, links: [{entity: "POWER", key: "carpa1/extractor", role: "extractor"}], settings: []}],
    async (lista, envios) => {
      const card = tarjeta("carpa1"), quitar = $("[data-quitar-equipo]", card);
      assert(quitar?.closest(".pie-quitar") && !quitar.closest("summary"), "«Quitar equipo» no está en el pie");
      card.open = true;
      assert(!$(".device-removal", card), "quedó el quitar viejo dentro de Editar");
      await clic(quitar);
      assert(quitar.textContent === "Confirmar: quitar Carpa", "el primer toque no confirma con el nombre: " + quitar.textContent);
      assert($("[data-quitar-panel]", card).checkVisibility(), "no muestra qué se pierde");
      assert(!envios.some(([op]) => op === "remove"), "quitó con un solo toque");
      await clic(quitar);
      await until(() => envios.some(([op, b]) => op === "remove" && b.id === "carpa1"), "el remove");
      await until(() => $$(".toast").some((t) => t.textContent.includes("Carpa quitado")), "el aviso «Carpa quitado»");
    }));

  await test("salidas: riego propone Bomba y Zona 1; Guardar dice qué casilla falta; «Elegir» va primero", async () => {
    const f0 = window.fetch;
    window.fetch = (u, o = {}) => (!o.method || o.method === "GET") ? f0(u, o)
      : Promise.resolve(new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}}));
    const ctx = {state: {outputs: [], sensors: []}, rules: [], keys: [], virtuals: [], programs: [], controllers: [], devices: []};
    const tarjetas = [];
    try {
      const riego = deviceCard({id: "riego1", name: "riego1", label: "", host: "192.0.2.83", port: 80, driver: "esphome", status: "new", kind: "",
        user: "", auth: false, cp_node: true, silent: false, last_seen_age_s: 1, firmware: {project: "canopilot.riego"},
        seen: ["switch/Bomba", "switch/Zona 1", "switch/Luz test"], units: {}, links: [], settings: []}, {prime_s: []}, () => {}, ctx);
      document.body.append(riego); tarjetas.push(riego);
      await clic($("[data-configurar-salidas]", riego));
      const valor = (e) => $(`[data-salida="${e}"]`, riego)?.value;
      assert(valor("switch/Bomba") === "bomba" && valor("switch/Zona 1") === "zona1" && valor("switch/Luz test") === "",
        "riego no propuso Bomba/Zona 1: " + [valor("switch/Bomba"), valor("switch/Zona 1"), valor("switch/Luz test")].join(","));
      const pot = deviceCard({id: "pot80", name: "pot80", label: "", host: "192.0.2.84", port: 80, driver: "tasmota", status: "new", kind: "",
        user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, seen: ["POWER"], units: {}, links: [], settings: []}, {prime_s: []}, () => {}, ctx);
      document.body.append(pot); tarjetas.push(pot);
      await clic($("[data-configurar-salidas]", pot));
      const familia = $('[data-familia="potencia"]', pot);
      if (familia) await clic(familia);
      await a80Elegir($('[data-salida="POWER"]', pot), "calefactor");
      await clic($("[data-revisar]", pot));
      const guardarS = $("[data-guardar-salidas]", pot), motivo = $("[data-motivo-guardar]", pot);
      assert(guardarS.disabled && motivo && !motivo.hidden && motivo.textContent === "Falta tildar una confirmación de arriba.",
        "Guardar apagado sin decir por qué: " + (motivo && motivo.textContent));
      const casilla = $("[data-confirma-conexion]", pot);
      casilla.click(); await sleep(30);
      assert(!guardarS.disabled && motivo.hidden, "con la casilla tildada sigue el motivo");
      const sel = select({"1": "Zona 1", "2": "Zona 2", "": "Elegir una zona"}, "");
      assert(sel.options[0].value === "" && sel.options[0].textContent === "Elegir una zona", "«Elegir una zona» no va primero");
    } finally { window.fetch = f0; tarjetas.forEach((t) => t.remove()); }
  });

  await test("equipos: un humidificador de Tasmota no se llama «Potencia»; los puntos de chip se nombran por magnitud", async () => {
    const ctx = {state: {outputs: [], sensors: []}, rules: [], keys: [], virtuals: [], programs: [], controllers: [], devices: []};
    const card = deviceCard({id: "enchufe1", name: "enchufe1", label: "Enchufe", host: "192.0.2.85", port: 80, driver: "tasmota", status: "confirmed",
      kind: "potencia", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, seen: ["POWER"], units: {},
      links: [{entity: "POWER", key: "enchufe1/humidificador", role: "humidificador"}], settings: []}, {prime_s: []}, () => {}, ctx);
    try {
      document.body.append(card);
      const pill = $("summary .pill", card).textContent;
      assert(pill === "Humidificador", "la tarjeta dice «" + pill + "», no la función de su salida");
    } finally { card.remove(); }
    const lugares = ["a80c/sht4x_44", "a80c/scd4x_62", "a80c/bh1750_23"];
    assert(nombrePunto("a80c/sht4x_44", lugares) === "Temperatura y humedad", "sht4x: " + nombrePunto("a80c/sht4x_44", lugares));
    assert(nombrePunto("a80c/scd4x_62", lugares) === "CO₂", "scd4x: " + nombrePunto("a80c/scd4x_62", lugares));
    const dos = ["a80c/sht4x_44", "a80c/sht3x_45"];
    assert(nombrePunto("a80c/sht4x_44", dos) === "Temperatura y humedad 44", "dos chips iguales no se separan: " + nombrePunto("a80c/sht4x_44", dos));
  });
