  const arranqueClima = (puntos) => {
    const units = {};
    for (const punto of puntos) {
      units["sensor/Temperatura clima_" + punto] = "°C";
      units["sensor/Humedad clima_" + punto] = "%";
    }
    return {id: "clima-amigo", status: "new", room: "Sala", driver: "esphome", kind: "clima", host: "127.0.0.1",
      port: 9310, units, seen: Object.keys(units), links: [], settings: []};
  };
  const arranquePotencia = {id: "pot-amigo", status: "new", room: "Sala", driver: "esphome", kind: "", host: "127.0.0.1",
    port: 9312, seen: ["switch/Salida 2"], links: [], settings: []};
  const arranqueSalida = {key: "pot-amigo/salida_2", on: false, observed: false, owner: "", manual: false};
  const arranquePaso = () => $("[data-arranque-paso]");
  const conArranque = async (fn) => {
    const state = await get("state");
    Object.assign(state, {room: "Sala", sensors: [], outputs: [], controllers: [], devices: {silent: []}, shortcut: null});
    const datos = {state, devices: {devices: []}, controllers: {controllers: []}, virtuals: {virtuals: []},
      shortcuts: {shortcuts: [{id: "fumigar", name: "Fumigar", actions: [{target: "ventilador", do: "off"}, {target: "luz", do: "off"}]}]},
      rules: {rules: [{id: "fuga-de-luz", name: "Fuga de luz", enabled: true,
        when: {kind: "sensor", key: "clima-amigo/bh1750_23/lux"}, do: [{kind: "switch", output: "pot-amigo/lamparas", on: false}]},
        {id: "plantilla", name: "Plantilla apagada", enabled: false,
          when: {kind: "sensor", key: "clima-amigo/bh1750_23/lux"}, do: [{kind: "switch", output: "pot-amigo/lamparas", on: false}]}]}};
    const enviados = [], fetchPrevio = window.fetch;
    const responder = (body, status = 200) => Promise.resolve(new Response(JSON.stringify(body), {status}));
    window.fetch = (url, opciones) => {
      const ruta = new URL(url, location.href).pathname.replace(/^\/cp\/api\//, "");
      if (opciones?.method === "POST") {
        enviados.push({ruta, body: JSON.parse(opciones.body)});
        return responder(ruta === "point-slots" ? {point_slots: {"clima-amigo/sht3x_44": "A", "clima-amigo/sht3x_45": "B"}} : {});
      }
      if (Object.hasOwn(datos, ruta)) return datos[ruta] ? responder(datos[ruta]) : responder({error: "sin datos"}, 503);
      return fetchPrevio(url, opciones);
    };
    try { await fn(datos, enviados); } finally { window.fetch = fetchPrevio; }
  };
  const lecturaArranque = (d, puntos = ["sht3x_44"]) => {
    const clima = arranqueClima(puntos);
    clima.status = "confirmed";
    clima.links = puntos.flatMap((p) => [
      {entity: "sensor/Temperatura clima_" + p, key: clima.id + "/" + p + "/temp", role: ""},
      {entity: "sensor/Humedad clima_" + p, key: clima.id + "/" + p + "/rh", role: ""}
    ]);
    d.devices.devices.push(clima);
    d.state.sensors = clima.links.map(({key}) => ({key, value: 24, age_s: 0}));
    return clima;
  };

  await test("instalación vacía: muestra un siguiente paso y dependencias pendientes", async () => {
    await conArranque(async (d, enviados) => {
      await abrir("estado", true);
      assert(arranquePaso()?.dataset.arranquePaso === "detectar", "Estado vacío no guía a conectar el primer Clima");
      assert($("#app [data-arranque-paso] a.btn")?.getAttribute("href") === "#dispositivos?alta=clima", "falta acceso a Equipos con el alta de Clima abierta");
      assert(/Fuga de luz/.test($("[data-arranque-reglas]")?.textContent || ""), "falta la regla con referencias ausentes");
      assert(!/Plantilla apagada/.test($("[data-arranque-reglas]")?.textContent || ""), "una plantilla desactivada figura pendiente");
      assert(/Fumigar/.test($("[data-arranque-atajos]")?.textContent || ""), "falta el atajo con destinos ausentes");
      assert(!enviados.length, "mostrar el arranque escribió en el master");
      d.devices = null;
      await abrir("estado", true);
      assert(!arranquePaso(), "se anunció una sala vacía después de fallar /devices");
    });
  });

  // Sin equipos la portada compacta no muestra Atajos; Notas prueba que Estado ya se dibujó.
  await test("reglas lentas: Estado se muestra mientras esperan las reglas", async () => {
    await conArranque(async () => {
      const fetchPrevio = window.fetch;
      let soltar;
      window.fetch = (url, opciones) => String(url).endsWith("/cp/api/rules")
        ? new Promise((resolve) => { soltar = () => resolve(fetchPrevio(url, opciones)); })
        : fetchPrevio(url, opciones);
      const entrada = abrir("estado", true);
      try {
        await until(() => soltar, "que se pidan las reglas");
        await until(() => arranquePaso() && $('[data-portada="notas"]'), "Estado utilizable con reglas pendientes", 1200);
        assert(!$("[data-arranque-reglas]"), "se informó sobre reglas que todavía no llegaron");
        soltar();
        await until(() => $("[data-arranque-reglas]"), "aviso de reglas cuando llega la respuesta");
      } finally {
        window.fetch = fetchPrevio;
        soltar?.();
        await entrada;
      }
    });
  });

  // Con un equipo a la vista, el Atajo se puede usar mientras esperan las reglas.
  await test("reglas lentas: con un equipo, Atajos se usa mientras esperan las reglas", async () => {
    await conArranque(async (d) => {
      d.devices.devices.push(arranquePotencia);
      const fetchPrevio = window.fetch;
      let soltar;
      window.fetch = (url, opciones) => String(url).endsWith("/cp/api/rules")
        ? new Promise((resolve) => { soltar = () => resolve(fetchPrevio(url, opciones)); })
        : fetchPrevio(url, opciones);
      const entrada = abrir("estado", true);
      try {
        await until(() => soltar, "que se pidan las reglas");
        await until(() => arranquePaso() && $('[data-shortcut="fumigar"]'), "Atajos utilizable con reglas pendientes", 1200);
        assert(!$('[data-shortcut="fumigar"]').disabled, "el Atajo quedó deshabilitado mientras esperan las reglas");
        soltar();
      } finally {
        window.fetch = fetchPrevio;
        soltar?.();
        await entrada;
      }
    });
  });

  await test("primer Clima con un SHT: confirma el equipo y espera una lectura propia", async () => {
    await conArranque(async (d, enviados) => {
      d.devices.devices.push(arranqueClima(["sht3x_44"]));
      await abrir("estado", true);
      assert(arranquePaso()?.dataset.arranquePaso === "confirmar", "Estado no distingue el Clima anunciado");
      const link = $("a.btn", arranquePaso());
      await clic(link);
      const tarjeta = await until(() => $("[data-device-id=clima-amigo][open]"), "el Clima abierto desde Estado");
      const claves = $$("[data-capacidad]", tarjeta).map((li) => li.dataset.clave);
      assert(claves.join(",") === "clima-amigo/sht3x_44/temp,clima-amigo/sht3x_44/rh", "claves de un SHT: " + claves);
      await clic($("[data-resumen-capacidades] button", tarjeta));
      const confirmacion = await until(() => enviados.find((r) => r.ruta === "devices/confirm"), "confirmación del Clima");
      d.devices.devices = [{...d.devices.devices[0], ...confirmacion.body, status: "confirmed"}];
      d.state.sensors = [{key: "virtual/temp", value: 29}, {key: claves[0], value: null}];
      await abrir("estado", true);
      assert(arranquePaso()?.dataset.arranquePaso === "lectura", "una lectura virtual o vencida avanzó el paso");
      d.state.sensors[1].value = 24;
      await until(() => arranquePaso()?.dataset.arranquePaso === "asignar", "el avance automático con la primera lectura");
      assert(/24\s*°C/.test(arranquePaso().textContent), "Estado no muestra la lectura física del Clima en el siguiente paso");
    });
  });

  await test("primer Clima con dos SHT: preserva cuatro claves y lee cualquiera de los dos puntos", async () => {
    await conArranque(async (d) => {
      const clima = lecturaArranque(d, ["sht3x_44", "sht3x_45"]);
      d.state.sensors.slice(0, 2).forEach((s) => { s.value = null; });
      await abrir("estado", true);
      assert(arranquePaso()?.dataset.arranquePaso === "asignar", "el segundo SHT no cuenta como primera lectura");
      d.devices.devices[0] = arranqueClima(["sht3x_44", "sht3x_45"]);
      await abrir("dispositivos", true);
      const claves = $$("[data-capacidad]").map((li) => li.dataset.clave);
      assert(claves.length === 4 && new Set(claves).size === 4 && clima.links.every((l) => claves.includes(l.key)),
        "las claves de los dos SHT se mezclaron: " + claves);
    });
  });

  await test("Estado: al perder el Clima se ve la última lectura y vuelve solo", async () => {
    await conArranque(async (d) => {
      const clima = lecturaArranque(d);
      clima.label = "Clima de la sala";
      await abrir("estado", true);
      assert(arranquePaso()?.dataset.arranquePaso === "asignar", "no se vio la lectura inicial");
      clima.silent = true; clima.alive = false; clima.last_seen_age_s = 600;
      d.state.devices.silent = [clima.id];
      for (const s of d.state.sensors) Object.assign(s, {last_value: s.value, last_value_age_s: 600, value: null});
      await abrir("estado", true);
      const texto = arranquePaso()?.textContent || "";
      assert(/Clima de la sala sin contacto.*Último contacto hace 10\s*min.*Última lectura.*24\s*°C/.test(texto), texto);
      assert(!/primera lectura/i.test(texto), "el corte volvió al estado inicial");
      clima.silent = false; clima.alive = true; d.state.devices.silent = [];
      for (const s of d.state.sensors) { s.value = s.last_value; delete s.last_value; delete s.last_value_age_s; }
      await until(() => arranquePaso()?.dataset.arranquePaso === "asignar", "la recuperación sin recargar");
    });
  });

  await test("porcentaje ambiguo: explica No usar y sólo vincula HR si lo destildo", async () => {
    await conArranque(async (d, enviados) => {
      const clima = arranqueClima([]);
      clima.kind = "";
      clima.units = {"sensor/Temperatura": "°C", "sensor/Humedad": "%"};
      clima.seen = Object.keys(clima.units);
      d.devices.devices.push(clima);
      await abrir("dispositivos", true);
      const fila = $('[data-capacidad="sensor/Humedad"]');
      const omitir = $("[data-usar]", fila);
      assert(!omitir.checked && !fila.dataset.clave, "el porcentaje ambiguo se vinculó por defecto");
      assert(/un % sin más datos.*Marcar «Usar»/.test(fila.textContent), "falta explicar cómo vincular el porcentaje ambiguo");
      await clic(omitir);
      assert(fila.dataset.clave === "clima-amigo/rh" && !enviados.length, "destildar no propuso HR o escribió antes de confirmar");
      await clic(omitir);
      assert(!fila.dataset.clave, "volver a tildar no omitió la HR");
      await clic(omitir);
      await clic($("[data-resumen-capacidades] button"));
      const alta = await until(() => enviados.find((r) => r.ruta === "devices/confirm"), "alta explícita de HR");
      assert(alta.body.links.some((l) => l.entity === "sensor/Humedad" && l.key === "clima-amigo/rh"), "la HR no viajó al master");
    });
  });

  await test("Potencia sin roles: lleva al botón de configurar salidas sin mandar órdenes", async () => {
    await conArranque(async (d, enviados) => {
      lecturaArranque(d);
      d.devices.devices.push({...arranquePotencia});
      await abrir("estado", true);
      assert(arranquePaso()?.dataset.arranquePaso === "asignar", "el nodo Potencia sin roles contó como salida lista");
      assert(/Configurar salidas/.test(arranquePaso().textContent), "Estado no nombra el control que hay que abrir");
      await clic($("a.btn", arranquePaso()));
      const tarjeta = await until(() => $("[data-device-id=pot-amigo][open]"), "la Potencia abierta desde Estado");
      const cab = $("[data-configurar-equipo]", tarjeta), interno = $("[data-configurar-salidas]", tarjeta);
      const mostrados = [cab, interno].filter((el) => el && visible(el));
      assert(mostrados.length === 1 && !enviados.some((r) => r.ruta !== "point-slots"), "se ven " + mostrados.length + " Configurar salidas");
    });
  });

  await test("primera salida: abre la fila y distingue reposo, discrepancia y orden reportada", async () => {
    localStorage.removeItem("cp-web:hitos-arranque");  // el hito de un test anterior no cuenta
    await conArranque(async (d, enviados) => {
      lecturaArranque(d);
      d.devices.devices.push({...arranquePotencia, status: "confirmed", kind: "potencia",
        links: [{entity: "switch/Salida 2", key: arranqueSalida.key, role: "extractor"}]});
      const o = {...arranqueSalida};
      d.state.outputs.push(o);
      await abrir("estado", true);
      assert(arranquePaso()?.dataset.arranquePaso === "verificar", "el reposo sin orden se dio por verificado");
      await clic($("button", arranquePaso()));
      const fila = $('details[data-key="pot-amigo/salida_2"]');
      assert(fila.open && visible(fila), "la primera salida siguió plegada u oculta");
      assert(!enviados.some((r) => r.ruta !== "point-slots"), "abrir la salida mandó una orden");
      Object.assign(o, {on: true, manual: true, owner: "manual", command: {cause: "manual"}, effective_command: {on: true}});
      await until(() => /distinto/.test(arranquePaso()?.textContent || ""), "que Estado indique la discrepancia");
      o.observed = true;
      await until(() => !arranquePaso(), "la guía cierra con la primera orden reportada");
      assert(hitosArranque()[d.state.room]?.key === o.key, "no registró la salida que reportó la orden");
    });
  });
