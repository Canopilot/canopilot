  // Encontrar un equipo y probar la dirección antes de incorporarlo.
  // El alta normal sólo incorpora una ficha que responde; «Agregar sin contacto» es la opción avanzada.
  // Corren contra el master real del sim (sim/cuarto.sh): el equipo que contesta es el ESPHome simulado «candidato» en el
  // puerto base+5, sin registrar (el resto de los puertos ya tiene su equipo). Los textos son los visibles; nada de nombres internos.
  const pw1Estado = async () => {
    const {devices} = await get("devices");
    return {ids: devices.map((d) => d.id), devices, puertoClima: devices.find((d) => d.id === "clima1").port};
  };
  // Deja el registro como estaba: quita todo equipo que el test haya creado (nunca los que ya estaban).
  const pw1Limpiar = async (ids) => {
    for (const d of (await get("devices")).devices) if (!ids.includes(d.id)) await post("devices/remove", {id: d.id});
  };
  const pw1Alta = async () => {
    await abrir("dispositivos", true);
    const alta = $("#app details.alta-editor");
    alta.open = true;
    $$("details", alta).forEach((x) => { x.open = true; });
    await sleep(60);
    return alta;
  };
  const pw1Llenar = async (alta, {tipo = "esphome", ip, puerto, nombre}) => {
    const sel = campo(alta, "Tipo");
    sel.value = tipo; sel.dispatchEvent(new Event("change", {bubbles: true}));
    await escribir(campo(alta, "IP"), ip);
    await escribir(campo(alta, "Puerto"), puerto);
    if (nombre) await escribir(campo(alta, "Nombre"), nombre);
  };
  const pw1Boton = (raiz, texto) => $$("button", raiz).find((b) => b.textContent.trim() === texto);
  const pw1Texto = (el) => (el?.innerText || el?.textContent || "").replace(/\s+/g, " ").trim();

  await test("el inventario vacío dice qué pasó con mDNS en vez de prometer autodetección", async () => {
    await conEstado(() => {}, async () => {
      const t = ($("#app").textContent || "").replace(/\s+/g, " ").trim();  // textContent: incluye lo plegado
      const estado = /mDNS[^.|]{0,90}(desactivad|sin informaci|buscando|sin candidatos|encontr)/i.exec(t)
        || /(desactivad|sin informaci|buscando|sin candidatos)[^.|]{0,90}mDNS/i.exec(t);
      assert(estado, "Equipos vacío no dice el estado de mDNS (desactivado, buscando, última pasada o sin información): " + t.slice(0, 600));
      if (!/buscando|última pasada|ultima pasada|sin candidatos|encontr/i.test(estado[0])) {
        assert(!/aparecen solos/i.test(t), "promete autodetección («aparecen solos») cuando mDNS no está buscando: " + estado[0]);
      }
      assert(/Zigbee|MQTT/.test(t), "no distingue el descubrimiento local de lo que llega por MQTT/Zigbee");
    }, "dispositivos", {devices: {devices: []}});
  });

  await test("IP o puerto inválidos se marcan en su campo, con el mensaje asociado y el foco en el primer inválido", async () => {
    const alta = await pw1Alta();
    await pw1Llenar(alta, {ip: "", puerto: "6053"});
    await clic(pw1Boton(alta, "Agregar"));
    let ip = campo(alta, "IP");
    assert(ip.getAttribute("aria-invalid") === "true" && document.activeElement === ip, "IP vacía: el campo IP no quedó marcado ni enfocado");
    const idAyuda = ip.getAttribute("aria-describedby");
    assert(idAyuda && /IP|IPv4/.test(pw1Texto(document.getElementById(idAyuda.split(" ")[0]))), "el mensaje de IP no está asociado al campo (aria-describedby)");
    await pw1Llenar(alta, {ip: "127.0.0.1", puerto: "70000"});
    await clic(pw1Boton(alta, "Agregar"));
    const puerto = campo(alta, "Puerto");
    assert(puerto.getAttribute("aria-invalid") === "true" && document.activeElement === puerto, "puerto fuera de rango: el campo Puerto no quedó marcado ni enfocado");
    const idPuerto = puerto.getAttribute("aria-describedby");
    assert(idPuerto && /puerto/i.test(pw1Texto(document.getElementById(idPuerto.split(" ")[0]))), "el mensaje del puerto no está asociado al campo");
    assert(!(await get("devices")).devices.some((d) => d.host === "127.0.0.1" && d.port === 70000), "registró un equipo con puerto inválido");
  });

  await test("un puerto sin respuesta no registra nada, conserva lo escrito, marca el puerto y enlaza Diagnóstico", async () => {
    const {ids, puertoClima} = await pw1Estado();
    const cerrado = puertoClima + 40;
    try {
      const alta = await pw1Alta();
      await pw1Llenar(alta, {ip: "127.0.0.1", puerto: String(cerrado), nombre: "pw1cerrado"});
      await clic(pw1Boton(alta, "Agregar"));
      await until(() => new RegExp("No responde en 127\\.0\\.0\\.1:" + cerrado).test(pw1Texto($("#app"))), "el aviso de que ese puerto no responde", 30000);
      const {devices} = await get("devices");
      assert(!devices.some((d) => d.port === cerrado), "el equipo que no respondió quedó registrado: " + JSON.stringify(devices.filter((d) => d.port === cerrado).map((d) => [d.id, d.status])));
      const t = pw1Texto($("#app"));
      assert(!/Quedó agregado|Agregado\. Probando/.test(t), "dice que lo agregó cuando no respondió");
      const alta2 = $("#app details.alta-editor");
      assert(campo(alta2, "IP").value === "127.0.0.1" && campo(alta2, "Puerto").value === String(cerrado) && campo(alta2, "Nombre").value === "pw1cerrado", "no preservó lo escrito");
      const puerto = campo(alta2, "Puerto");
      assert(puerto.getAttribute("aria-invalid") === "true" && document.activeElement === puerto, "el puerto que no respondió no quedó marcado ni enfocado");
      assert($$("#app a").some((a) => /Diagnóstico/.test(a.textContent) && /^#ajustes/.test(a.getAttribute("href") || "")), "falta el enlace a Ajustes → Diagnóstico");
    } finally { await pw1Limpiar(ids); }
  });

  await test("un puerto que contesta con otro protocolo (Shelly, Tasmota) no se registra", async () => {
    const {ids, puertoClima} = await pw1Estado();
    try {
      for (const [tipo, nombre] of [["shelly", "Shelly"], ["tasmota", "Tasmota"]]) {
        const alta = await pw1Alta();
        await pw1Llenar(alta, {tipo, ip: "127.0.0.1", puerto: String(puertoClima), nombre: "pw1-" + tipo});
        await clic(pw1Boton(alta, "Agregar"));
        await until(() => new RegExp("No responde|no respondió|no es un " + nombre + "|Conectado:|Agregado\\. Probando", "i").test(pw1Texto($("#app"))) && !/Probando la conexión/.test(pw1Texto($("#app"))), "que termine la prueba de " + tipo, 30000);
        const nuevos = (await get("devices")).devices.filter((d) => !ids.includes(d.id));
        assert(!nuevos.length, tipo + ": un equipo que no habla ese protocolo quedó registrado: " + JSON.stringify(nuevos.map((d) => [d.id, d.driver, d.status])));
        assert(new RegExp(nombre).test(pw1Texto($("#app details.alta-editor"))), tipo + ": el aviso no nombra el protocolo probado");
        await pw1Limpiar(ids);
      }
    } finally { await pw1Limpiar(ids); }
  });

  await test("un equipo que responde abre la revisión de señales en la misma pantalla con «Registrar …» como acción principal", async () => {
    const {ids, puertoClima} = await pw1Estado();
    const candidato = puertoClima + 5;
    try {
      const alta = await pw1Alta();
      await pw1Llenar(alta, {ip: "127.0.0.1", puerto: String(candidato), nombre: "pw1ok"});
      const agregar = pw1Boton(alta, "Agregar");
      agregar.click(); agregar.click();  // doble clic: una sola ficha
      const ficha = await until(() => $$("#app [data-device-id]").find((c) => c.dataset.deviceId === "pw1ok"), "la ficha del equipo que respondió", 30000);
      try { await until(() => $$("button", ficha).some((b) => /^Registrar/.test(b.textContent.trim())), "el botón «Registrar …» en la ficha", 20000); }
      catch (e) { throw new Error(e.message + " (abierta: " + ficha.open + "; botones: " + $$("button", ficha).map((b) => b.textContent.trim()).join(" | ") + ")"); }
      assert(location.hash.startsWith("#dispositivos"), "la revisión sacó al usuario de Equipos: " + location.hash);
      assert(ficha.open, "la ficha del equipo que respondió quedó cerrada: la revisión de señales no se abrió sola");
      assert($$("button", ficha).filter((b) => /^Registrar/.test(b.textContent.trim()) && visible(b)).length === 1, "no hay una única acción «Registrar» visible");
      assert($$("input[type=checkbox]", ficha).some((x) => visible(x)), "la selección de señales no es editable");
      await until(() => /\d[\d,.]*\s*(°C|%|lx|ppm)/.test(pw1Texto(ficha)), "una muestra viva de las señales", 15000);
      const propios = (await get("devices")).devices.filter((d) => d.port === candidato);
      assert(propios.length === 1 && propios[0].status === "new", "el doble clic o el alta dejó " + propios.length + " fichas: " + JSON.stringify(propios.map((d) => [d.id, d.status])));
    } finally { await pw1Limpiar(ids); }
  });

  await test("«Agregar sin contacto» es la opción avanzada: deja la ficha «pendiente de contacto» sin ninguna función operativa", async () => {
    const {ids, puertoClima} = await pw1Estado();
    const cerrado = puertoClima + 41;
    try {
      const alta = await pw1Alta();
      await pw1Llenar(alta, {ip: "127.0.0.1", puerto: String(cerrado), nombre: "pw1offline"});
      const avanzada = pw1Boton(alta, "Agregar sin contacto");
      assert(avanzada, "falta la opción «Agregar sin contacto»");
      assert(avanzada.closest("details") && avanzada.closest("details") !== alta, "«Agregar sin contacto» no está en una sección avanzada aparte del alta normal");
      await clic(avanzada);
      const ficha = await until(() => $$("#app [data-device-id]").find((c) => c.dataset.deviceId === "pw1offline"), "la ficha preparada sin contacto", 15000);
      ficha.open = true;
      assert(/pendiente de contacto/i.test(pw1Texto(ficha)), "la ficha no dice «pendiente de contacto»: " + pw1Texto(ficha).slice(0, 300));
      assert(!$$("button", ficha).some((b) => /^Registrar|^Configurar salidas|^Probar salida/.test(b.textContent.trim()) && visible(b)), "ofrece registrar, configurar o probar un equipo que nunca respondió");
      assert(!/Listo|operativ/i.test(pw1Texto($("summary", ficha))), "declara operativa una ficha sin contacto");
    } finally { await pw1Limpiar(ids); }
  });
