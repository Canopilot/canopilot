  // Equipos · Potencia: vista propia, bornera CHN con contacto, bloque Luz, Puerta y aviso de protección.
  const p12Pot = (extra) => ({id: "pot12", name: "pot12", label: "", host: "192.0.2.40", port: 80, driver: "esphome", status: "confirmed",
    kind: "potencia", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, seen: [], units: {}, settings: [], links: [], ...extra});
  const p12Aj = (entity, value, extra = {}) => ({entity, name: entity.slice(entity.indexOf("/") + 1), kind: entity.slice(0, entity.indexOf("/")), value, ...extra});
  const p12Ctx = (devices = [], sensors = []) => ({state: {outputs: [], sensors}, rules: [], keys: [], virtuals: [], programs: [], controllers: [], devices});
  // fetch simulado: GET devices devuelve el equipo con los ajustes ya aplicados; el ajuste `falla` responde 500. Lo demás va al master del sim.
  const p12Mock = (d, falla = null) => {
    const m = {posts: [], f0: window.fetch, d: JSON.parse(JSON.stringify(d))};
    const json = (x, status = 200) => new Response(JSON.stringify(x), {status, headers: {"Content-Type": "application/json"}});
    window.fetch = async (u, o = {}) => {
      const ruta = String(u).replace(/^.*\/cp\/api\//, "");
      if (!o.method || o.method === "GET") return ruta === "devices" ? json({devices: [m.d]}) : m.f0(u, o);
      const body = JSON.parse(o.body || "{}");
      m.posts.push({ruta, body});
      if (ruta === "devices/setting") {
        if (body.entity === falla) return json({error: "rechazado"}, 500);
        m.d.settings = m.d.settings.map((s) => s.entity === body.entity ? {...s, value: body.value} : s);
      }
      return json({ok: true});
    };
    m.fin = () => { window.fetch = m.f0; };
    return m;
  };
  const p12Abrir = async (d, contexto = p12Ctx()) => {
    const card = deviceCard(d, {id: "Sala", prime_s: []}, () => {}, contexto);
    card.open = true;
    document.body.append(card);
    await clic($("[data-configurar-salidas]", card));
    return card;
  };
  const p12Fila = (card, e) => $$("[data-editor-fila]", card).find((x) => x.dataset.editorFila === e);
  const p12Sel = (card, e) => $(`[data-salida="${e}"]`, card);
  const p12Texto = (el) => (el?.textContent || "").replace(/ /g, " ").trim();

  await test("potencia: #dispositivos/<id> muestra sólo esa tarjeta abierta con «← Equipos»; el listado ofrece «Configurar salidas» en Potencia y Riego; un id que no está lo dice", async () => {
    const {devices} = await api("devices");
    const d = devices.find((x) => x.status !== "new") || devices[0];
    assert(d, "el sim no tiene equipos");
    await abrir("dispositivos", true);
    // Sólo el Potencia y el Riego llevan «Configurar salidas»: es un botón en el cuerpo de la tarjeta (no en la cabecera) que abre el editor ahí mismo.
    const familia = (x) => ({"canopilot.potencia": "potencia", "canopilot.riego": "riego"})[x.firmware?.project] || String(x.kind || "").toLowerCase();
    const botones = $$("#app [data-configurar-salidas]").filter((b) => !b.hidden);
    const ids = botones.map((b) => b.closest("[data-device-id]").dataset.deviceId);
    const esperados = devices.filter((x) => x.status !== "new" && ["potencia", "riego"].includes(familia(x))).map((x) => x.id);
    assert(botones.length > 0 && ids.length === esperados.length && esperados.every((id) => ids.includes(id)), "«Configurar salidas» en " + ids.join(",") + "; se esperaba en " + esperados.join(","));
    assert(botones.every((b) => b.textContent === "Configurar salidas" && !b.closest("summary") && b.closest("details.equipo")), "el botón no dice «Configurar salidas» o está en la cabecera");
    // El botón abre el editor en su tarjeta; ya no navega a la vista propia. Esa vista se alcanza por ?configurar-salidas=<id> (la usa Riego).
    const idSalidas = ids[0];
    const tarjetaSalidas = botones[0].closest("details.equipo");
    tarjetaSalidas.open = true;
    botones[0].click();
    await until(() => tarjetaSalidas._editor(), "el editor de salidas abierto en su tarjeta");
    location.hash = "#dispositivos/" + encodeURIComponent(idSalidas) + "?configurar-salidas=" + encodeURIComponent(idSalidas);
    await until(() => { const t = $('#app details.equipo[data-device-id="' + idSalidas + '"]'); return t && $$("#app details.equipo").length === 1 && t._editor?.(); }, "la vista propia con el editor de salidas abierto");
    pendiente = null;
    await abrir("dispositivos/" + encodeURIComponent(d.id), true);
    const tarjetas = $$("#app details.equipo[data-device-id]");
    assert(tarjetas.length === 1 && tarjetas[0].dataset.deviceId === d.id && tarjetas[0].open, "la vista propia no muestra sólo esa tarjeta abierta");
    assert($("#app [data-volver-equipos]")?.getAttribute("href") === "#dispositivos" && /Equipos/.test($("#app [data-volver-equipos]").textContent), "falta «← Equipos»");
    assert($$("#app [data-configurar-salidas]").every((b) => b.closest("details.equipo") === tarjetas[0]) && !$("#app details.alta-editor"), "la vista propia repite «Configurar salidas» en otra tarjeta o el alta");
    await abrir("dispositivos/" + encodeURIComponent("no-existe-12"), true);
    assert(p12Texto($("#app [data-equipo-ausente]")) === "Ese equipo ya no está" && $("#app [data-volver-equipos]"), "un id inexistente no dice «Ese equipo ya no está» con la vuelta");
    assert(!$("#app details.equipo"), "un id inexistente mostró tarjetas");
  });

  const p12Bornera = () => p12Pot({seen: ["switch/Salida 5", "switch/Salida 8"],
    settings: [p12Aj("switch/Salida 5 NC", 0), p12Aj("switch/Salida 8 NC", 1), p12Aj("number/Salida 5 min apagado", 240, {min: 0, max: 3600, unit: "s"})],
    links: [{entity: "switch/Salida 5", key: "pot12/deshumidificador", role: "deshumidificador", label: "", apagar_sin_dueno: true}]});

  await test("potencia: cada fila es CHN con su contacto y «Configurar CHN»; opciones nuevas; sin aviso NC viejo ni tildes NC en Avanzado", async () => {
    const card = await p12Abrir(p12Bornera());
    try {
      const f8 = p12Fila(card, "switch/Salida 8"), f5 = p12Fila(card, "switch/Salida 5");
      assert(/^CH8/.test(p12Texto($("label", f8))) && /^CH5/.test(p12Texto($("label", f5))), "las filas no se titulan CHN: " + p12Texto($("label", f8)));
      assert(p12Texto($("[data-contacto]", f8)) === "Sin corriente en el relé: carga conectada (NC)", "contacto CH8: " + p12Texto($("[data-contacto]", f8)));
      assert(p12Texto($("[data-contacto]", f5)) === "Sin corriente en el relé: carga desconectada (NA)", "contacto CH5: " + p12Texto($("[data-contacto]", f5)));
      const config = $("details[data-borne-config]", f8);
      assert(config && !config.open && /Configurar CH8/.test(p12Texto($("summary", config))), "falta «Configurar CH8» cerrado");
      assert($("[data-contacto-nc]", config).checked && !$("[data-contacto-nc]", p12Fila(card, "switch/Salida 5")).checked, "el toggle NC no sigue el ajuste");
      assert($("[data-salida-label]", config), "el nombre no está dentro de «Configurar CH8»");
      const textos = [...p12Sel(card, "switch/Salida 8").options].map((o) => o.textContent);
      assert(textos.includes("Nada conectado (queda apagada)") && textos.includes("Sólo manual y reglas") && !textos.some((t) => /No la uso|Sin función/.test(t)), "opciones: " + textos.join(" | "));
      assert(!/No la uso pide|Sin función quita/.test(card.textContent) && !$("[data-aviso-salida8]", card), "quedaron los párrafos o el aviso NC viejo");
      await elegir(p12Sel(card, "switch/Salida 8"), "otro");
      assert(config.open, "«Otro» no abrió «Configurar CH8»");
      const av = avanzado(p12Bornera(), {id: "Sala"}, null, null);
      assert(!$$("[data-campo]", av).some((x) => / NC$/.test(x.dataset.campo)), "Avanzado sigue mostrando las tildes Salida N NC");
      assert($$("h3", av).some((x) => p12Texto(x) === "CH5 · Deshumidificador"), "Avanzado no titula «CH5 · Deshumidificador»: " + $$("h3", av).map(p12Texto).join(" | "));
    } finally { card.remove(); }
  });

  await test("potencia: Guardar manda el contacto con devices/setting, espera que /devices lo muestre y recién después confirma; si falla, no confirma", async () => {
    for (const falla of [null, "switch/Salida 8 NC"]) {
      const d = p12Bornera(), m = p12Mock(d, falla), card = await p12Abrir(d);
      try {
        await clic($("[data-contacto-nc]", p12Fila(card, "switch/Salida 8")));
        assert(p12Texto($("[data-contacto]", p12Fila(card, "switch/Salida 8"))) === "Sin corriente en el relé: carga desconectada (NA)", "la línea no sigue al toggle");
        await clic($("[data-revisar]", card));
        assert(p12Texto($("[data-revisar-contacto]", card)) === "CH8: NC → NA", "la revisión no lista «CH8: NC → NA»");
        assert(p12Texto($("[data-aviso-contacto]", card)) === "Cambiar el contacto apaga esa salida.", "falta el aviso del apagado");
        assert(m.posts.length === 0, "Revisar envió algo");
        await clic($("[data-guardar-salidas]", card));
        if (!falla) {
          await until(() => m.posts.some((p) => p.ruta === "devices/confirm"), "confirm");
          assert(m.posts[0].ruta === "devices/setting" && m.posts[0].body.entity === "switch/Salida 8 NC" && m.posts[0].body.value === 0 && m.posts[0].body.device === "pot12",
            "el primer pedido no fue el ajuste NC: " + JSON.stringify(m.posts));
          assert(m.posts.findIndex((p) => p.ruta === "devices/confirm") === 1, "el confirm no fue después del ajuste: " + JSON.stringify(m.posts.map((p) => p.ruta)));
        } else {
          await until(() => !$("[data-fallo-ajuste]", card).hidden, "aviso del ajuste fallido");
          assert(/CH8 · contacto/.test($("[data-fallo-ajuste]", card).textContent), "no dice cuál falló: " + $("[data-fallo-ajuste]", card).textContent);
          assert(!m.posts.some((p) => p.ruta === "devices/confirm"), "mandó el confirm tras un ajuste fallido");
        }
      } finally { m.fin(); card.remove(); }
    }
  });

  const p12Luz = (extra = {}) => p12Pot({seen: ["switch/Salida 1", "switch/Salida 2", "switch/Lámparas", "light/Luces dim"],
    settings: [p12Aj("switch/Salida 1 NC", 0), p12Aj("switch/Salida 2 NC", 0), p12Aj("switch/Salida 1 en Lámparas", 1), p12Aj("switch/Salida 2 en Lámparas", 0),
      p12Aj("switch/Escalonar lámparas", 1), p12Aj("number/Espera entre lámparas", 2, {min: 0, max: 60, unit: "s", step: 0.5})],
    links: [{entity: "switch/Lámparas", key: "pot12/lamparas", role: "", label: "", apagar_sin_dueno: false}], ...extra});

  await test("potencia: bloque Luz con la aclaración, Brillo (dimmer) y «Lámparas · N salidas» cerrada; cada CH una vez; agregar, quitar con destino y guardar en orden", async () => {
    const d = p12Luz(), m = p12Mock(d), card = await p12Abrir(d);
    try {
      const bloque = $("[data-bloque-luz]", card), seccion = $("[data-lamparas-seccion]", card);
      assert(bloque && !bloque.hidden && /^Canopilot prende con el horario las salidas de la lista «Lámparas»/.test(p12Texto($("[data-luz-explica]", bloque))), "falta la aclaración de Luz: " + p12Texto(bloque));
      assert(seccion && !seccion.open && p12Texto($("[data-lamparas]", seccion)) === "Lámparas · 1 salida", "la sección no arranca cerrada con «Lámparas · 1 salida»: " + p12Texto($("[data-lamparas]", seccion)));
      assert(!p12Fila(card, "switch/Lámparas") && p12Fila(card, "light/Luces dim")?.closest("[data-bloque-luz]") && /^Brillo \(dimmer\)/.test(p12Texto($("label", p12Fila(card, "light/Luces dim")))), "Brillo o la fila Lámparas");
      assert($('[data-campo="switch/Escalonar lámparas"]', seccion)?.checked && $('[data-campo="number/Espera entre lámparas"]', seccion), "escalonar y espera no viven en la sección");
      const f1 = p12Fila(card, "switch/Salida 1"), f2 = p12Fila(card, "switch/Salida 2");
      assert(f1.closest("[data-lamparas-filas]") && !$("[data-lamparas-filas]", card).contains(f2), "CH1 no está en Lámparas o CH2 no está en Salidas");
      assert(!$("[data-lampara]", f1).hidden && f1.querySelector("details[data-borne-config]").hidden && $("[data-contacto]", f1).hidden, "la lámpara muestra función, contacto o «Configurar»");
      assert($$("[data-editor-fila]", card).filter((x) => x.dataset.editorFila === "switch/Salida 1").length === 1, "CH1 aparece dos veces");
      assert(!$("[data-titulo-salidas]", card).hidden && p12Texto($("[data-titulo-salidas]", card)) === "Salidas", "falta el título «Salidas»");
      const visibles = [...p12Sel(card, "switch/Salida 2").options].filter((o) => !o.hidden).map((o) => o.value);
      assert(!visibles.includes("@lampara") && !visibles.includes("luz"), "CH2 ofrece Lámpara o Luz: " + visibles.join(","));
      await elegir($("[data-agregar-lampara]", seccion), "switch/Salida 2");
      assert(f2.closest("[data-lamparas-filas]") && p12Texto($("[data-lamparas]", seccion)) === "Lámparas · 2 salidas", "agregar CH2 no lo pasó a Lámparas");
      await clic($("[data-quitar-lampara]", f1));
      assert(!f1.closest("[data-lamparas-filas]") && p12Sel(card, "switch/Salida 1").value === "" && $("[data-revisar]", card).disabled, "quitar CH1 no pide destino en Salidas");
      await elegir(p12Sel(card, "switch/Salida 1"), "extractor");
      assert(!$("[data-revisar]", card).disabled, "con destino, Revisar sigue deshabilitado");
      assert(m.posts.length === 0, "editar envió algo");
      await clic($("[data-revisar]", card));
      await clic($("[data-guardar-salidas]", card));
      await until(() => m.posts.some((p) => p.ruta === "devices/confirm"), "confirm");
      const orden = m.posts.map((p) => p.ruta === "devices/setting" ? p.body.entity + "=" + p.body.value : p.ruta);
      assert(JSON.stringify(orden) === JSON.stringify(["switch/Salida 1 en Lámparas=0", "switch/Salida 2 en Lámparas=1", "devices/confirm"]), "orden: " + orden.join(", "));
      const links = Object.fromEntries(m.posts.at(-1).body.links.map((l) => [l.entity, l]));
      assert(!links["switch/Salida 2"] && links["switch/Salida 1"]?.role === "extractor", "CH2 lámpara llevó enlace propio o CH1 no quedó extractor");
      assert(links["switch/Lámparas"]?.role === "" && links["switch/Lámparas"].apagar_sin_dueno === false, "«Lámparas» no quedó encendiendo el grupo: " + JSON.stringify(links["switch/Lámparas"]));
      const av = avanzado(p12Luz(), {id: "Sala"}, null, null);
      assert(!$$("[data-campo]", av).some((x) => /en Lámparas$|Escalonar|Espera entre/.test(x.dataset.campo)), "Avanzado repite la Luz");
    } finally { m.fin(); card.remove(); }
    // Un CH que ya era Luz la conserva; uno nuevo no la ofrece.
    const heredada = p12Luz({links: [...p12Luz().links, {entity: "switch/Salida 2", key: "pot12/luz2", role: "luz", label: ""}]}), c3 = await p12Abrir(heredada);
    try {
      assert(p12Sel(c3, "switch/Salida 2").value === "luz", "el rol Luz heredado no se conserva");
    } finally { c3.remove(); }
  });

  await test("potencia: sin lámparas «Lámparas · 0 salidas» y el grupo «Nada conectado»; sin sensor de luz, Agregar sigue habilitado y un CH no ofrece Luz", async () => {
    const d = p12Luz(), m = p12Mock(d), card = await p12Abrir(d);
    try {
      await clic($("[data-quitar-lampara]", p12Fila(card, "switch/Salida 1")));
      await elegir(p12Sel(card, "switch/Salida 1"), "extractor");
      assert(p12Texto($("[data-lamparas]", card)) === "Lámparas · 0 salidas", "sin lámparas: " + p12Texto($("[data-lamparas]", card)));
      await clic($("[data-revisar]", card));
      await clic($("[data-guardar-salidas]", card));
      await until(() => m.posts.some((p) => p.ruta === "devices/confirm"), "confirm");
      const grupo = m.posts.at(-1).body.links.find((l) => l.entity === "switch/Lámparas");
      assert(grupo?.apagar_sin_dueno === true && grupo.no_use === true, "«Lámparas» sin CH no quedó «Nada conectado»: " + JSON.stringify(grupo));
    } finally { m.fin(); card.remove(); }
    // Sin sensor de luz el grupo se arma igual: de noche el master corta el relé. Ningún sensor es requisito.
    const nueva = p12Luz({links: [], settings: p12Luz().settings.map((s) => s.entity === "switch/Salida 1 en Lámparas" ? {...s, value: 0} : s)});
    const c2 = await p12Abrir(nueva);
    try {
      assert(!$("[data-motivo-luz]", c2) && !/Falta un sensor de luz/.test(c2.textContent), "pide un sensor de luz: " + p12Texto($("[data-bloque-luz]", c2)));
      assert(!$("[data-agregar-lampara]", c2).disabled, "Agregar lámpara deshabilitado sin sensor de luz");
      assert(/De noche las corta, salvo que haya dim y un sensor de luz en la sala/.test(p12Texto($("[data-luz-explica]", c2))), "la aclaración no dice el corte de noche: " + p12Texto($("[data-luz-explica]", c2)));
      const opciones = [...p12Sel(c2, "switch/Salida 2").options].filter((o) => !o.hidden && !o.disabled).map((o) => o.value);
      assert(!opciones.includes("luz"), "con el bloque Luz, un CH ofrece la Función Luz: " + opciones.join(","));
    } finally { c2.remove(); }
  });

  await test("potencia: contacto en toggle; una lámpara no tiene toggle, va en NA y se ofrece confirmarlo; agregar un CH en NC o sin lectura se traba; cancelar no envía nada", async () => {
    const conNC = (nc1, nc2) => p12Luz({settings: p12Luz().settings.map((s) => s.entity === "switch/Salida 1 NC" ? {...s, value: nc1} : s.entity === "switch/Salida 2 NC" ? {...s, value: nc2} : s)});
    let d = conNC(1, 1), m = p12Mock(d), card = await p12Abrir(d);
    try {
      const f1 = p12Fila(card, "switch/Salida 1"), f2 = p12Fila(card, "switch/Salida 2");
      assert(p12Texto($("[data-lampara-nc]", f1)).startsWith("CH1: contacto NC. Quitar la lámpara o confirmar el cambio a NA"), "la lámpara en NC no lo dice: " + p12Texto(f1));
      assert($("[data-contacto-nc]", f2)?.checked && p12Texto($("label", $("[data-contacto-nc]", f2).parentElement.parentElement)) === "Normalmente cerrado (NC)", "CH2 no tiene el toggle NC prendido");
      await elegir($("[data-agregar-lampara]", card), "switch/Salida 2");
      assert(!f2.closest("[data-lamparas-filas]") && p12Texto($("[data-motivo-agregar]", card)) === "Pasar CH2 a NA antes de agregarlo", "sumó un CH en NC: " + p12Texto($("[data-motivo-agregar]", card)));
      await clic($("[data-lampara-na]", f1));
      assert(!$("[data-lampara-nc]", f1), "confirmar NA no sacó el aviso");
      await clic($("[data-revisar]", card));
      assert(p12Texto($("[data-aviso-contacto]", card)) === "Cambiar el contacto apaga esa salida.", "falta el aviso del apagado");
      await clic($("[data-guardar-salidas]", card));
      await until(() => m.posts.some((p) => p.ruta === "devices/confirm"), "confirm");
      assert(m.posts[0].ruta === "devices/setting" && m.posts[0].body.entity === "switch/Salida 1 NC" && m.posts[0].body.value === 0, "no mandó CH1 a NA primero: " + JSON.stringify(m.posts[0]));
    } finally { m.fin(); card.remove(); }
    d = conNC(0, null); m = p12Mock(d); card = await p12Abrir(d);
    try {
      const f2 = p12Fila(card, "switch/Salida 2");
      assert(p12Texto($("[data-contacto]", f2)) === "Esperando lectura del contacto", "sin valor no dice que espera: " + p12Texto($("[data-contacto]", f2)));
      await elegir($("[data-agregar-lampara]", card), "switch/Salida 2");
      assert(!f2.closest("[data-lamparas-filas]") && p12Texto($("[data-motivo-agregar]", card)) === "Esperando lectura del contacto", "sumó un CH sin lectura del contacto");
      await clic($("[data-contacto-nc]", f2));
      assert(p12Texto($("[data-contacto]", f2)) === "Sin corriente en el relé: carga conectada (NC)", "la línea no sigue al toggle");
      await clic($$("button", $("[data-editor-salidas]", card)).find((b) => p12Texto(b) === "Cancelar"));
      assert(m.posts.length === 0, "abrir, tocar y cancelar envió algo");
    } finally { m.fin(); card.remove(); }
  });

  const p12Valvula = (puerto, extra = {}) => p12Pot({seen: ["switch/Salida 7", "switch/Salida 11", "switch/Valvula CO2"],
    settings: [p12Aj("select/Puerto de la válvula CO2", puerto, {kind: "select", options: Array.from({length: 12}, (_, i) => "CH" + (i + 1))}), p12Aj("number/CO2 tope por hora", 120)],
    links: [{entity: "switch/Salida 11", key: "pot12/salida_11", role: "co2_valvula", label: "", apagar_sin_dueno: true},
      {entity: "switch/Valvula CO2", key: "pot12/co2_valvula", role: "", label: "", apagar_sin_dueno: true, no_use: true}],
    admitted_roles: Object.fromEntries(["switch/Salida 7", "switch/Salida 11", "switch/Valvula CO2"].map((e) => [e, {potencia: ["extractor", "co2_valvula", "otro"]}])), ...extra});

  await test("potencia: la válvula de CO₂ va en NA: no se tilda NC ni se guarda en un CH en NC; la que ya estaba en NC avisa y deja guardar", async () => {
    const con = (nc7, nc11) => { const d = p12Valvula("CH11"); return {...d, settings: [...d.settings, p12Aj("switch/Salida 7 NC", nc7), p12Aj("switch/Salida 11 NC", nc11)]}; };
    const revisar = (card) => $("[data-revisar]", card);
    let d = con(1, 0), m = p12Mock(d), card = await p12Abrir(d);
    try {
      const f7 = p12Fila(card, "switch/Salida 7"), f11 = p12Fila(card, "switch/Salida 11");
      assert($("[data-contacto-nc]", f11).disabled && !$("[data-contacto-nc]", f7).disabled, "la válvula en NA deja tildar NC");
      await elegir(p12Sel(card, "switch/Salida 11"), "otro");
      assert(!$("[data-contacto-nc]", f11).disabled, "CH11 sin la válvula sigue sin poder pasar a NC");
      await elegir(p12Sel(card, "switch/Salida 11"), "extractor");
      await elegir(p12Sel(card, "switch/Salida 7"), "co2_valvula");
      assert(p12Texto($("[data-valvula-nc]", f7)).startsWith("CH7: contacto NC. La válvula de CO₂ va en NA"), "CH7 en NC no lo dice: " + p12Texto(f7));
      assert(revisar(card).disabled, "deja guardar la válvula en un CH en NC");
      await clic($("[data-valvula-na]", f7));
      assert(!$("[data-valvula-nc]", f7) && !revisar(card).disabled, "confirmar NA no destrabó");
      await clic(revisar(card));
      for (const c of $$("[data-confirma-conexion]", card)) await clic(c);
      await clic($("[data-guardar-salidas]", card));
      await until(() => m.posts.some((p) => p.ruta === "devices/confirm"), "confirm");
      assert(m.posts[0].body.entity === "switch/Salida 7 NC" && m.posts[0].body.value === 0, "no pasó CH7 a NA antes de guardar: " + JSON.stringify(m.posts[0]));
    } finally { m.fin(); card.remove(); }
    d = con(0, 1); m = p12Mock(d); card = await p12Abrir(d);
    try {
      const f11 = p12Fila(card, "switch/Salida 11");
      assert($("[data-valvula-nc]", f11) && !$("[data-contacto-nc]", f11).disabled, "la que ya estaba en NC no avisa o no deja pasarla a NA");
      await elegir(p12Sel(card, "switch/Salida 7"), "extractor");
      assert(!revisar(card).disabled, "una válvula que ya estaba en NC traba el resto");
    } finally { m.fin(); card.remove(); }
  });

  await test("potencia: válvula de CO₂ con selector de puerto: sin fila aparte ni selector en Avanzado; borne sin confirmar con «Reintentar» que relee; apertura de la última hora", async () => {
    const card = await p12Abrir(p12Valvula("CH11"));
    try {
      assert(!p12Fila(card, "switch/Valvula CO2"), "sigue la fila «Valvula CO2»");
      assert(p12Sel(card, "switch/Salida 11").value === "co2_valvula", "CH11 no muestra la válvula");
    } finally { card.remove(); }
    const av = avanzado(p12Valvula("CH11"), {id: "Sala"}, null, null);
    assert(!/Puerto de la válvula/.test(av.textContent), "Avanzado sigue ofreciendo el puerto");
    const enlace = p12Valvula("CH11").links[0];
    const hora = (v) => p12Texto(lineasValvula(p12Valvula("CH11", v === undefined ? {} : {co2_valve_hour_s: v}), enlace).find((x) => x.dataset.valvulaHora !== undefined));
    assert(hora(150) === "Abierta en la última hora: 2 min 30 s", "150 s: " + hora(150));
    assert(hora(0) === "Abierta en la última hora: 0 s" && hora(null) === "Abierta en la última hora: Sin lectura" && hora(undefined) === "", "0, null o sin dato: " + [hora(0), hora(null), hora(undefined)].join(" | "));
    // El borne lo dice el master por salida (valve_port, 9b35503d): la web ya no lo deduce de los ajustes.
    const borne = (confirmed) => ({outputs: [{key: enlace.key, valve_port: {channel: "CH11", confirmed}}]});
    assert(!lineasValvula(p12Valvula("CH11"), enlace, borne(true)).some((x) => x.dataset.valvulaBorne !== undefined), "CH11 confirmado avisa borne sin confirmar");
    // Sin lo que publica el master no hay aviso: la web no recalcula el puerto (UX p13 (8)).
    assert(!lineasValvula(p12Valvula("CH7"), enlace).some((x) => x.dataset.valvulaBorne !== undefined), "avisa el borne sin que el master lo diga");
    for (const [releido, pide] of [["CH7", true], ["CH11", false]]) {
      const d = p12Valvula("CH7"), m = p12Mock({...d, settings: d.settings.map((s) => s.kind === "select" ? {...s, value: releido} : s)});
      try {
        const aviso = lineasValvula(d, enlace, borne(false)).find((x) => x.dataset.valvulaBorne !== undefined);
        assert(aviso && /^No se confirmó el borne de la válvula/.test(p12Texto(aviso)), "sin el aviso del borne");
        document.body.append(aviso);
        await clic($("[data-valvula-reintentar]", aviso));
        await until(() => !$("[data-valvula-reintentar]", aviso).disabled, "reintento");
        const pedido = m.posts.find((p) => p.ruta === "devices/setting");
        assert(pide ? pedido?.body.entity === "select/Puerto de la válvula CO2" && pedido.body.value === "CH11" : !pedido, `releído ${releido}: ` + JSON.stringify(m.posts));
        aviso.remove();
      } finally { m.fin(); }
    }
  });

  await test("potencia: Señales sin Prendido, Temperatura chip ni la apertura de la válvula; corrección sólo con unidad y con ejemplo en esa unidad", async () => {
    const d = p12Pot({seen: ["sensor/Prendido", "sensor/Temperatura chip", "sensor/CO2 valvula ultima hora", "sensor/Temperatura", "sensor/Humedad", "sensor/CO2", "sensor/WiFi senal", "sensor/Cuenta"],
      units: {"sensor/Prendido": "s", "sensor/Temperatura chip": "°C", "sensor/CO2 valvula ultima hora": "s", "sensor/Temperatura": "°C", "sensor/Humedad": "%", "sensor/CO2": "ppm", "sensor/WiFi senal": "dBm", "sensor/Cuenta": ""}});
    const card = deviceCard(d, {id: "Sala", prime_s: []}, () => {}, p12Ctx());
    try {
      const fila = (e) => $$("[data-entidad]", card).find((x) => x.dataset.entidad === e);
      for (const e of ["sensor/Prendido", "sensor/Temperatura chip", "sensor/CO2 valvula ultima hora"]) assert(!fila(e), "se ve " + e);
      const ayudaDe = (e) => p12Texto($(".tooltip", $("[data-offset]", fila(e))?.parentElement));
      assert(ayudaDe("sensor/Temperatura") === "Si marca 25 °C y la referencia es 24 °C, ingresar −1.", "°C: " + ayudaDe("sensor/Temperatura"));
      assert(ayudaDe("sensor/Humedad") === "Si marca 60 % y la referencia es 57 %, ingresar −3.", "%: " + ayudaDe("sensor/Humedad"));
      assert(ayudaDe("sensor/CO2") === "Si marca 650 ppm y la referencia es 700 ppm, ingresar +50.", "ppm: " + ayudaDe("sensor/CO2"));
      assert(!$("[data-offset]", fila("sensor/WiFi senal")) && !$("[data-offset]", fila("sensor/Cuenta")), "un diagnóstico o una señal sin unidad tiene Corrección");
    } finally { card.remove(); }
    const enlazada = deviceCard(p12Pot({seen: ["sensor/Prendido"], units: {"sensor/Prendido": "s"}, links: [{entity: "sensor/Prendido", key: "pot12/arranque", role: "", label: ""}]}), {id: "Sala", prime_s: []}, () => {}, p12Ctx());
    assert($$("[data-entidad]", enlazada).some((x) => x.dataset.entidad === "sensor/Prendido"), "una señal oculta ya enlazada desaparece y el guardado la perdería");
  });

  const p12Puerta = () => p12Pot({seen: ["binary_sensor/Puerta", "switch/Salida 8"],
    settings: [p12Aj("switch/Salida 8 NC", 1), p12Aj("switch/Invertir puerta", 0), p12Aj("switch/Puerta corta CO2", 1)],
    links: [{entity: "binary_sensor/Puerta", key: "pot12/puerta", role: "puerta", label: ""}]});

  await test("potencia: la Puerta es un interruptor con lectura en vivo; invertir y cortar CO₂ viven en la fila, con su Guardar, y salen de Avanzado", async () => {
    const d = p12Puerta(), m = p12Mock(d);
    const card = deviceCard(d, {id: "Sala", prime_s: []}, () => {}, p12Ctx([], [{key: "pot12/puerta", value: 1}]));
    document.body.append(card);
    try {
      const fila = $$("[data-entidad]", card).find((x) => x.dataset.entidad === "binary_sensor/Puerta");
      const llave = $("[data-puerta-conectada]", fila), ajustes = $("[data-puerta-ajustes]", fila);
      assert(llave?.checked && /Hay un contacto de puerta conectado/.test(llave.closest("label").textContent), "falta el interruptor encendido");
      assert($$("select", fila).every((s) => s.closest("[hidden]")), "la fila sigue mostrando el selector Función");
      assert(p12Texto($("[data-puerta-lectura]", fila)) === "Lectura: Abierta", "lectura: " + p12Texto($("[data-puerta-lectura]", fila)));
      assert(!ajustes.hidden && /Invertir lectura/.test(ajustes.textContent) && /Cortar el CO₂ con la puerta abierta/.test(ajustes.textContent), "faltan los dos ajustes");
      await clic($('[data-campo="switch/Invertir puerta"]', ajustes));
      await clic($("[data-guardar-puerta]", ajustes));
      await until(() => m.posts.length, "ajuste de puerta");
      assert(m.posts[0].ruta === "devices/setting" && m.posts[0].body.entity === "switch/Invertir puerta" && m.posts[0].body.value === 1, "Guardar no mandó Invertir: " + JSON.stringify(m.posts));
      await clic(llave);
      assert(ajustes.hidden && $$("select", fila)[0].value === "", "apagado, el rol no quedó vacío o los ajustes siguen a la vista");
      assert(!$$("[data-campo]", avanzado(p12Puerta(), {id: "Sala"}, null, null)).some((x) => /puerta/i.test(x.dataset.campo)), "Avanzado repite los ajustes de la puerta");
    } finally { m.fin(); card.remove(); }
  });

  await test("potencia: el aviso de protección nombra CHN · función, explica el bloqueo y da lo pedido y lo leído; la marca dice lo mismo, corto", async () => {
    const pedido = (state, read) => ({entity: "number/Salida 5 piso apagado", output: "pot12/deshumidificador", value: 180, state, ...(read === undefined ? {} : {read})});
    const casos = [
      [pedido("failed", 0), "CH5 · Deshumidificador: la Potencia no confirmó la protección del compresor. Hasta que la confirme no se prende. Pedida: 180 s · leída: 0 s."],
      [pedido("failed", null), "CH5 · Deshumidificador: la Potencia no confirmó la protección del compresor. Hasta que la confirme no se prende. Sin lectura."],
      [pedido("pending"), "CH5 · Deshumidificador: esperando que la Potencia confirme la protección del compresor."]];
    for (const [u, esperado] of casos) {
      const card = deviceCard(p12Pot({...p12Bornera(), protection_updates: [u]}), {id: "Sala", prime_s: []}, () => {}, p12Ctx());
      document.body.append(card);
      try {
        assert(p12Texto($("[data-protection-state]", card)) === esperado, "aviso: " + p12Texto($("[data-protection-state]", card)));
        const marca = $("[data-protection-mark]", card);
        assert(!marca.hidden && /^CH5: /.test(marca.title) && (u.state === "failed") === /no confirmó/.test(marca.title), "marca: " + marca.title);
      } finally { card.remove(); }
    }
  });

  await test("potencia: «differs» dice el piso que tiene y el que hace falta; «Aplicar protección» muestra los cuatro tiempos y manda el piso recién al confirmar", async () => {
    const piso = (read) => ({entity: "number/Salida 5 piso apagado", output: "pot12/deshumidificador", value: 180, state: "differs", read});
    const base = p12Bornera();
    const d = (read) => ({...base, protection_updates: [piso(read)], settings: [...base.settings, p12Aj("number/Salida 5 min prendido", 0),
      p12Aj("number/Salida 5 max prendido", 0), p12Aj("number/Salida 5 descanso", 0), p12Aj("number/Salida 5 piso apagado", 0)]});
    const tarjeta = (x) => { const card = deviceCard(x, {id: "Sala", prime_s: []}, () => {}, p12Ctx()); card.open = true; document.body.append(card); return card; };
    const textos = [[0, "CH5 · Deshumidificador: la Potencia tiene 0 s de piso de compresor; hace falta 180 s. Hasta que se aplique no se prende."],
      [null, "CH5 · Deshumidificador: la Potencia no informó el piso del compresor; hace falta 180 s. Hasta que se aplique no se prende."]];
    for (const [read, esperado] of textos) {
      const card = tarjeta(d(read));
      try {
        assert(p12Texto($('[data-protection-state="differs"]', card)) === esperado, "aviso: " + p12Texto($("[data-protection-updates]", card)));
        const marca = $("[data-protection-mark]", card);
        assert(!marca.hidden && /^CH5: falta aplicar la protección$/.test(marca.title), "marca: " + marca.title);
      } finally { card.remove(); }
    }
    for (const falla of [null, "number/Salida 5 piso apagado"]) {
      const m = p12Mock(d(0), falla), card = tarjeta(d(0));
      try {
        const revision = $("[data-revision-proteccion]", card), aplicar = $("[data-aplicar-proteccion]", card);
        await clic(aplicar);
        await until(() => !revision.hidden, "Aplicar protección no mostró la revisión");
        assert(p12Texto($("[data-tiempos-proteccion]", card)) === "Mín. prendido 0 → 300 s · mín. apagado 240 → 300 s · máx. prendido 0 → 0 s · descanso 0 → 900 s",
          "tiempos: " + p12Texto($("[data-tiempos-proteccion]", card)));
        assert(!m.posts.length, "mandó algo antes de confirmar: " + JSON.stringify(m.posts));
        card._protecciones([piso(0)]);
        assert(revision.isConnected && !revision.hidden, "el repintado del sondeo cerró la revisión");
        await clic($("button", revision).parentElement.lastElementChild);
        assert(revision.hidden && !aplicar.hidden && !m.posts.length, "Cancelar mandó algo o dejó la revisión");
        await clic(aplicar);
        await until(() => !revision.hidden, "segunda revisión");
        await clic($("[data-confirmar-proteccion]", card));
        if (!falla) {
          await until(() => aplicar.disabled && p12Texto(aplicar) === "Aplicada", "no quedó «Aplicada» tras el eco");
          assert(JSON.stringify(m.posts.map((p) => p.body)) === JSON.stringify([{device: "pot12", entity: "number/Salida 5 piso apagado", value: 180}]), "posts: " + JSON.stringify(m.posts));
        } else {
          await until(() => !$("[data-fallo-proteccion]", card).hidden, "el rechazo no se mostró");
          assert(/^No se aplicó: /.test(p12Texto($("[data-fallo-proteccion]", card))) && !aplicar.disabled, "fallo: " + p12Texto($("[data-fallo-proteccion]", card)));
        }
      } finally { m.fin(); card.remove(); }
    }
  });
