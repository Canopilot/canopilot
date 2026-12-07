// Cada aviso abre su causa por identidad (id, clave, campo), no por el rótulo visible.
// Navegar es un hash: no reenvía un POST.

  const causaHash = (...partes) => "#" + partes.map((p) => encodeURIComponent(p)).join("/");
  const causaSalida = (key) => "#dispositivos?salida=" + encodeURIComponent(key);
  const causaControl = (sub, id) => "#control/" + sub + "/" + encodeURIComponent(id);
  const causaHref = (raiz) => $$("a", raiz).map((a) => a.getAttribute("href"));
  const causaLi = (marca) => $$(".avisos-activos li").find((li) => li.textContent.includes(marca));
  const causaNota = (re) => $$(".salud .notice").find((n) => re.test(n.textContent));
  const causaTarjeta = (id) => $$("#app [data-device-id]").find((e) => e.getAttribute("data-device-id") === id);
  const causaCampo = (id, clave) => $$("[data-campo]", causaTarjeta(id)).find((e) => e.getAttribute("data-campo") === clave);
  const causaEquipo = (id, extra = {}) => ({
    id, driver: "esphome", host: "192.0.2.40", port: 80, status: "confirmed", kind: "nodo", user: "", label: "",
    seen: [], settings: [], links: [], ...extra
  });
  const causaDispositivos = () => [
    causaEquipo("potencia", {
      label: "Clima", kind: "potencia", watch_paused: true, watch_pause_until: -1,
      seen: ["switch/Valvula CO2", "switch/Luz"],
      links: [
        {entity: "switch/Valvula CO2", key: "potencia/valvula_co2", role: "co2_valvula"},
        {entity: "switch/Luz", key: "potencia/luz", role: "luz"}
      ]
    }),
    causaEquipo("Clima", {label: "Sala", seen: ["sensor/Otro"], links: [{entity: "sensor/Otro", key: "Clima/temp", role: ""}]}),
    causaEquipo("clima2", {
      label: "Clima 2", seen: ["sensor/CO2 clima_s8_uart"],
      links: [{entity: "sensor/CO2 clima_s8_uart", key: "clima2/s8_uart/co2", role: "co2"}]
    }),
    causaEquipo("clima", {
      label: "Medidor",
      seen: ["sensor/Temperatura", "sensor/CO2 sala", "binary_sensor/Puerta", "binary_sensor/Falla"],
      links: [
        {entity: "sensor/Temperatura", key: "clima/temp", role: ""},
        {entity: "sensor/CO2 sala", key: "clima/co2", role: "co2"},
        {entity: "binary_sensor/Puerta", key: "clima/puerta", role: "puerta"},
        {entity: "binary_sensor/Falla", key: "clima/falla", role: "falla"}
      ]
    }),
    causaEquipo("nodo-nuevo", {status: "new", label: "Clima", links: [], seen: []})
  ];
  // Dibuja Estado con avisos y equipos de prueba. `posts` junta los POST de toda la visita.
  const causaEstado = async (fn) => {
    const fx = JSON.parse(JSON.stringify(await get("state")));
    const devices = causaDispositivos();
    fx.devices = {total: devices.length - 1, new: 1, silent: ["potencia"]};  // total = confirmados
    fx.co2_guard = {blocks: [{kind: "alto", text: "TXT bloqueo alto y el rótulo Clima"}], weak: true, max_ppm: 1500, rise_ppm_min: 30, ppm: 800, reading_block: ""};
    fx.time = {...(fx.time || {}), valid: true, est: false};
    fx.storage = {ok: false, kind: "disk", last_error: ""};
    fx.dropped = 0; fx.leaf_wet_min = 0; fx.config_errors = [];
    if (!Array.isArray(fx.outputs) || !fx.outputs.length) fx.outputs = [{key: "potencia/luz", on: false, observed: true}];
    const distinta = fx.outputs[0];
    distinta.on = false; distinta.observed = true;
    const alerts = {capacity: 128, history: [{key: "sin-senal:potencia", text: "TXT historia potencia", active: false, age_s: 3}], active: [
      {key: "sin-senal:potencia", text: "TXT señal potencia", age_s: 4, active: true},
      {key: "sin-senal:no-esta", text: "TXT señal ausente", age_s: 4, active: true},
      {key: "sin-lectura:clima/temp", text: "TXT sin lectura", age_s: 4, active: true},
      {key: "sin-lectura:fantasma/temp", text: "TXT lectura ausente", age_s: 4, active: true},
      {key: "puerta:clima/puerta#7", text: "TXT puerta", age_s: 4, active: true},
      {key: "falla:clima/falla#2", text: "TXT falla", age_s: 4, active: true},
      {key: "discrepan:clima|otro", text: "TXT discrepan", age_s: 4, active: true},
      {key: "temp-alta", text: "TXT temp alta", age_s: 4, active: true},
      {key: "temp-baja", text: "TXT temp baja", age_s: 4, active: true},
      {key: "temp-alta", text: "TXT temp alta con sensor", age_s: 4, active: true, ref: ["senal", "clima/temp"]},
      {key: "temp-alta", text: "TXT temp alta sensor ido", age_s: 4, active: true, ref: ["senal", "fantasma/temp"]},
      {key: "co2-alto", text: "TXT co2 alto", age_s: 4, active: true},
      {key: "co2-sube_cerrada", text: "TXT co2 sube", age_s: 4, active: true},
      {key: "co2-puerta", text: "TXT co2 puerta", age_s: 4, active: true},
      {key: "co2-congelado", text: "TXT co2 congelado", age_s: 4, active: true},
      {key: "co2-congelado", text: "TXT co2 congelado con sensor", age_s: 4, active: true, ref: ["senal", "clima/co2"]},
      {key: "co2-erratico:suelto", text: "TXT co2 erratico suelto", age_s: 4, active: true, ref: ["senal", "clima2/s8_uart/co2"]},
      {key: "co2-no-sube", text: "TXT co2 no sube", age_s: 4, active: true},
      {key: "no-enviada:potencia/luz", text: "TXT no enviada", age_s: 4, active: true},
      {key: "sin-flujo:riego/bomba", text: "TXT sin flujo", age_s: 4, active: true},
      {key: "manual-largo:potencia/luz", text: "TXT manual largo", age_s: 4, active: true},
      {key: "sin-dato:ambiente-1", text: "TXT sin dato", age_s: 4, active: true},
      {key: "regla:mi-regla:avisá ya", text: "TXT regla", age_s: 4, active: true},
      {key: "regla:id:con:texto", text: "TXT regla con ref", age_s: 4, active: true, ref: ["control", "reglas", "id:con"]},
      {key: "nombre-repetido:192.0.2.9:Clima", text: "TXT nombre repetido", age_s: 4, active: true},
      {key: "nombre-repetido:192.0.2.9:Clima", text: "TXT nombre con ref", age_s: 4, active: true, ref: ["dispositivos", "potencia"]},
      {key: "riego-valvula", text: "TXT valvula", age_s: 4, active: true},
      {key: "riego-plazo", text: "TXT plazo zona 4", age_s: 4, active: true, ref: ["riego", "1"]},
      {key: "riego-cortada", text: "TXT cortada", age_s: 4, active: true},
      {key: "riego-pausa", text: "TXT pausa riego", age_s: 4, active: true, ref: ["riego", "1"]},
      {key: "riego-marca", text: "TXT marca", age_s: 4, active: true},
      {key: "x", text: "Token del bot", age_s: 4, active: true}
    ]};
    const posts = [];
    const f0 = window.fetch;
    const json = (x) => Promise.resolve(new Response(JSON.stringify(x), {status: 200, headers: {"Content-Type": "application/json"}}));
    window.fetch = (u, o) => {
      if (o && o.method && o.method !== "GET") posts.push(String(u) + " " + o.method + " " + (o.body || ""));
      const url = String(u);
      if (url.endsWith("/cp/api/state")) return json(fx);
      if (url.endsWith("/cp/api/devices")) return json({devices});
      if (url.endsWith("/cp/api/alerts")) return json(alerts);
      // Los avisos de riego apuntan a la zona 1: tiene que existir (programa activo), porque la 1 ya no se muestra fija.
      if (url.endsWith("/cp/api/irrigation/programs") && !(o && o.method && o.method !== "GET"))
        return f0(u, o).then((r) => r.json()).then((j) => {
          const zonas = j.zones || [], z1 = zonas.find((p) => p.zone === 1);
          if (z1) z1.enabled = true; else zonas.push({...programaDefecto(1), enabled: true});
          return json({...j, zones: zonas});
        });
      return f0(u, o);
    };
    try { await abrir("estado"); await fn({fx, devices, posts, distinta}); }
    finally { window.fetch = f0; }
  };
  const causaIr = async (a, posts) => {
    const n = posts.length;
    a.click();
    return n;
  };
  const causaSinPost = (posts, desde, que) => assert(posts.length === desde && !posts.some((p) => /devices\/setting|backup/.test(p)), que + " reenvió: " + posts.slice(desde).join(" | "));

  await test("causa del aviso: cada tipo abre su campo y un rótulo no es clave", async () => {
    await causaEstado(async ({distinta}) => {
      const espera = (marca, href) => {
        const li = causaLi(marca);
        assert(li, "no está " + marca);
        if (href === null) assert(!causaHref(li).length, marca + " inventó " + causaHref(li).join(" "));
        else assert(causaHref(li).includes(href), marca + " → " + causaHref(li).join(" ") + " y se esperaba " + href);
      };
      espera("TXT señal potencia", causaHash("dispositivos", "potencia", "host"));
      espera("TXT señal ausente", causaHash("dispositivos", "no-esta", "host"));
      espera("TXT sin lectura", causaHash("dispositivos", "clima", "sensor/Temperatura"));
      espera("TXT lectura ausente", null);
      espera("TXT puerta", causaHash("dispositivos", "clima", "binary_sensor/Puerta"));
      espera("TXT falla", causaHash("dispositivos", "clima", "binary_sensor/Falla"));
      espera("TXT discrepan", causaHash("dispositivos", "clima", "sensor/Temperatura"));
      espera("TXT temp alta con sensor", causaHash("dispositivos", "clima", "sensor/Temperatura"));
      espera("TXT temp alta sensor ido", null);
      espera("TXT temp baja", causaHash("control", "ambiente"));
      espera("TXT co2 alto", causaHash("ajustes", "avisos", "co2_max_ppm"));
      espera("TXT co2 sube", causaHash("ajustes", "avisos", "co2_rise_ppm_min"));
      espera("TXT co2 puerta", causaHash("ajustes", "avisos", "co2_door_min"));
      espera("TXT co2 congelado con sensor", causaHash("dispositivos", "clima", "sensor/CO2 sala"));
      espera("TXT co2 erratico suelto", causaHash("dispositivos", "clima2", "sensor/CO2 clima_s8_uart"));
      espera("TXT co2 no sube", causaSalida("potencia/valvula_co2"));
      espera("TXT no enviada", causaSalida("potencia/luz"));
      espera("TXT sin flujo", causaSalida("riego/bomba"));
      espera("TXT manual largo", causaSalida("potencia/luz"));
      espera("TXT sin dato", causaControl("ambiente", "ambiente-1"));
      espera("TXT regla con ref", causaControl("reglas", "id:con"));
      espera("TXT nombre con ref", causaHash("dispositivos", "potencia"));
      espera("TXT plazo zona 4", causaHash("riego", "1"));
      espera("TXT pausa riego", causaHash("riego", "1"));
      espera("TXT marca", causaHash("ajustes", "historial"));
      espera("Token del bot", null);
      espera("TXT co2 congelado", null);
      espera("TXT valvula", null);
      espera("TXT cortada", null);
      espera("TXT nombre repetido", null);
      const tempAlta = $$(".avisos-activos li").filter((li) => li.textContent.includes("TXT temp alta") && !li.textContent.includes("con sensor") && !li.textContent.includes("sensor ido"));
      assert(tempAlta.length === 1 && causaHref(tempAlta[0]).includes(causaHash("control", "ambiente")), "temp-alta sin sensor: " + (tempAlta[0] && causaHref(tempAlta[0]).join(" ")));
      const regla = causaLi("TXT regla");
      assert(regla && !regla.textContent.includes("TXT regla con ref") && causaHref(regla).includes(causaControl("reglas", "mi-regla")), "regla: " + (regla && causaHref(regla).join(" ")));
      const historia = $$(".avisos-historial li").find((li) => li.textContent.includes("TXT historia potencia"));
      assert(historia && causaHref(historia).includes(causaHash("dispositivos", "potencia", "host")), "el historial no abre la causa: " + (historia && causaHref(historia).join(" ")));
      const pausa = $(".avisos-pausados a");
      assert(pausa && pausa.getAttribute("href") === causaHash("dispositivos", "potencia") && pausa.textContent === "Clima", "la pausa no abre el equipo: " + (pausa && pausa.getAttribute("href")));
      const senal = causaNota(/Sin señal:/);
      assert(senal && causaHref(senal).includes(causaHash("dispositivos", "potencia", "host")) && !causaHref(senal).some((h) => h && decodeURIComponent(h).includes("/Clima")), "sin señal usó el rótulo: " + (senal && causaHref(senal).join(" ")));
      const nuevo = causaNota(/equipos? nuevos?/);
      assert(nuevo && causaHref(nuevo).includes(causaHash("dispositivos", "nodo-nuevo")) && !causaHref(nuevo).includes("#dispositivos"), "el alta sigue en Equipos: " + (nuevo && causaHref(nuevo).join(" ")));
      const bloqueo = causaNota(/TXT bloqueo alto/);
      assert(bloqueo && causaHref(bloqueo).includes(causaHash("ajustes", "avisos", "co2_max_ppm")), "el bloqueo no abre el tope: " + (bloqueo && causaHref(bloqueo).join(" ")));
      const debil = causaNota(/no sube/i);
      assert(debil && causaHref(debil).includes(causaSalida("potencia/valvula_co2")), "el CO₂ que no sube: " + (debil && causaHref(debil).join(" ")));
      const disco = causaNota(/historial/i);
      assert(disco && causaHref(disco).includes(causaHash("ajustes", "historial")), "el disco no abre Historial: " + (disco && causaHref(disco).join(" ")));
      const orden = $('[data-aviso^="salida-distinta:"]');
      assert(orden && /Estado reportado distinto de la orden/.test(orden.textContent) && causaHref(orden).includes(causaSalida(distinta.key)), "la orden distinta: " + (orden && causaHref(orden).join(" ")));
      assert(!$$(".avisos-activos a, .salud a").some((a) => a.getAttribute("href") === "#dispositivos" || a.getAttribute("href") === "#riego" || a.getAttribute("href") === "#controladores" || a.getAttribute("href") === "#reglas"), "quedó un destino genérico");
    });
  });

  await test("causa del aviso: el campo correcto toma el foco, el objeto ausente avisa y no hay POST", async () => {
    await causaEstado(async ({posts}) => {
      // Cada causa se abre desde Estado: la pantalla de destino reemplaza la lista y el aviso deja de estar.
      const pieza = (marca) => marca instanceof RegExp ? causaNota(marca) : causaLi(marca);
      const ir = async (marca, listo) => {
        if (!pieza(marca)) {
          pendiente = null;
          if (location.hash !== "#estado") location.hash = "#estado"; else go();
          await until(() => pieza(marca), "que vuelva el aviso " + marca);
        }
        const li = pieza(marca);
        const a = $("a.causa-aviso", li);
        assert(a && a.tagName === "A" && a.getAttribute("href").startsWith("#"), marca + " no es un enlace");
        const desde = await causaIr(a, posts);
        await until(listo, "el destino de " + marca);
        causaSinPost(posts, desde, marca);
      };
      await ir("TXT señal ausente", () => $(".destino-ausente"));
      assert(!/^(INPUT|SELECT|TEXTAREA)$/.test(document.activeElement?.tagName || ""), "un objeto ausente enfocó " + document.activeElement?.tagName);
      await ir("TXT señal potencia", () => document.activeElement === causaCampo("potencia", "host"));
      // #dispositivos/<id>/<campo> abre la vista propia del equipo: la otra tarjeta no está o no tiene el foco.
      const otraTarjeta = causaTarjeta("Clima");
      assert(!otraTarjeta || !otraTarjeta.contains(document.activeElement), "el rótulo Clima abrió el otro equipo");
      await ir(/TXT bloqueo alto/, () => document.activeElement && document.activeElement.getAttribute("data-campo") === "co2_max_ppm");
      await ir("TXT pausa riego", () => $$("#app [data-zona]").some((z) => z.getAttribute("data-zona") === "1" && z.classList.contains("resaltado")));
      assert(posts.length === 0, "la visita mandó un POST: " + posts.join(" | "));
    });
  });

  await test("causa del aviso: la referencia de un ambiente o una regla abre ese id", async () => {
    const st = JSON.parse(JSON.stringify(await get("state")));
    st.outputs = [{key: "potencia/deshumidificador", climate: false, on: false, observed: false, owner: "", cause: ""}];
    st.sensors = [{key: "clima/temp", value: 24, age_s: 1}];
    const device = causaEquipo("potencia", {seen: ["sensor/Temperatura", "switch/Deshumidificador"], links: [
      {entity: "sensor/Temperatura", key: "clima/temp", role: ""},
      {entity: "switch/Deshumidificador", key: "potencia/deshumidificador", role: "deshumidificador"}
    ]});
    const f0 = window.fetch;
    const json = (x) => Promise.resolve(new Response(JSON.stringify(x), {status: 200, headers: {"Content-Type": "application/json"}}));
    window.fetch = (u, o) => {
      const url = String(u);
      if (o && o.method && o.method !== "GET") return f0(u, o);
      if (url.endsWith("/cp/api/state")) return json(st);
      if (url.endsWith("/cp/api/devices")) return json({devices: [device]});
      if (url.endsWith("/cp/api/controllers")) return json({controllers: [{id: "control-humedad", name: "Clima", variable: "rh", source: {op: "single", points: ["clima"]}, outputs: [{role: "deshumidificador"}]}]});
      if (url.endsWith("/cp/api/rules")) return json({rules: [{id: "temperatura-alta", name: "Avisos", enabled: true, when: {kind: "sensor", key: "clima/temp"}, if: [], do: [{kind: "switch", output: "potencia/deshumidificador", on: true}]}]});
      if (url.endsWith("/cp/api/data")) return json({keys: ["clima/temp"]});
      if (url.endsWith("/cp/api/room")) return json({name: "cuarto"});
      if (url.endsWith("/cp/api/virtuals")) return json({virtuals: []});
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const refs = $(`#app [data-device-references="potencia"]`);
      const ambiente = $('[data-referencia-control="control-humedad"] a', refs);
      const regla = $('[data-referencia-regla="temperatura-alta"] a', refs);
      assert(ambiente && ambiente.getAttribute("href") === causaControl("ambiente", "control-humedad") && ambiente.textContent === "Clima", "ambiente: " + (ambiente && ambiente.getAttribute("href") + " / " + ambiente.textContent));
      assert(regla && regla.getAttribute("href") === causaControl("reglas", "temperatura-alta") && regla.textContent === "Avisos", "regla: " + (regla && regla.getAttribute("href") + " / " + regla.textContent));
    } finally { window.fetch = f0; }
  });

  // Avisos con estado propio: cada POST alerts/dismiss marca `dismissed` como el master y el GET devuelve también los limpiados.
  // `alTras` llega al master justo después del POST (un aviso nuevo que no estaba entre los items).
  const avisosAlerta = (key, occurrence, extra = {}) => ({key, occurrence, text: "TXT " + key + " #" + occurrence, age_s: 4, active: true, dismissed: false, device: null, ...extra});
  const avisosBoton = (raiz, texto) => raiz && $$("button", raiz).find((b) => b.textContent.trim() === texto);
  const avisosBotonEquipo = (id) => { const t = causaTarjeta(id); return t ? $("[data-limpiar-equipo]", t) : null; };
  const avisosMock = async ({alertas = [], historial = [], devices = [], alTras = []}, fn) => {
    const f0 = window.fetch;
    const posts = [];  // sólo los alerts/dismiss de la visita
    const json = (x) => Promise.resolve(new Response(JSON.stringify(x), {status: 200, headers: {"Content-Type": "application/json"}}));
    window.fetch = (u, o) => {
      const url = String(u);
      if (o && o.method && o.method !== "GET") {
        if (!url.endsWith("/cp/api/alerts/dismiss")) return f0(u, o);
        posts.push({url, body: o.body || ""});
        let n = 0;
        for (const it of JSON.parse(o.body).items) for (const a of alertas) if (a.key === it.key && a.occurrence === it.occurrence && !a.dismissed) { a.dismissed = true; n++; }
        alertas.push(...alTras.splice(0));
        return json({dismissed: n});
      }
      if (url.endsWith("/cp/api/alerts")) return json({capacity: 128, history: historial, active: alertas});
      if (url.endsWith("/cp/api/devices")) return json({devices});
      return f0(u, o);
    };
    try { await fn({posts, alertas}); } finally { window.fetch = f0; }
  };

  await test("avisos del historial: 30 repeticiones con otra key en medio dan dos grupos, ×30 y ×1", async () => {
    const t = 1760000000;
    const cronologia = [];
    for (let i = 0; i < 30; i++) {
      cronologia.push({key: "temp-alta", active: true, text: "TXT alta " + i, epoch: t + i * 60, occurrence: i + 1});
      if (i === 14) cronologia.push({key: "co2-alto", active: true, text: "TXT co2 unico", epoch: t + i * 60 + 30, occurrence: 1});
    }
    await avisosMock({historial: cronologia.slice().reverse()}, async () => {
      await abrir("estado", true);
      const grupos = await until(() => { const g = $$(".avisos-historial .aviso-grupo"); return g.length === 2 && g; }, "dos grupos en el historial");
      const [repetida, unica] = grupos;
      assert(repetida.querySelector("summary").textContent.includes("×30"), "la key repetida no suma ×30: " + repetida.querySelector("summary").textContent);
      assert(repetida.querySelectorAll("li").length === 30, "filas del grupo repetido: " + repetida.querySelectorAll("li").length);
      assert(repetida.querySelector("summary").textContent.includes("TXT alta 29"), "el resumen no muestra el texto más reciente: " + repetida.querySelector("summary").textContent);
      assert(unica.querySelectorAll("li").length === 1 && !unica.querySelector("summary").textContent.includes("×"), "la key intercalada no quedó en un grupo de 1 sin ×: " + unica.querySelector("summary").textContent);
    });
  });

  await test("avisos del historial: cuatro sensores alternados dan cuatro grupos", async () => {
    const t = 1760000000;
    const claves = ["sin-senal:a", "sin-senal:b", "sin-lectura:c/temp", "puerta:d/puerta#1"];
    const cronologia = [];
    for (let ciclo = 0; ciclo < 3; ciclo++) claves.forEach((key, j) => cronologia.push({key, active: true, text: "TXT " + key + " " + ciclo, epoch: t + (ciclo * 4 + j) * 60, occurrence: ciclo * 4 + j + 1}));
    await avisosMock({historial: cronologia.slice().reverse()}, async () => {
      await abrir("estado", true);
      const grupos = await until(() => { const g = $$(".avisos-historial .aviso-grupo"); return g.length === 4 && g; }, "cuatro grupos en el historial");
      assert(grupos.every((g) => g.querySelectorAll("li").length === 3 && g.querySelector("summary").textContent.includes("×3")), "cada sensor debía tener 3 filas y ×3: " + grupos.map((g) => g.querySelector("summary").textContent).join(" | "));
    });
  });

  await test("avisos del historial: lo abierto sigue abierto cuando Estado se redibuja", async () => {
    const t = 1760000000;
    const cronologia = [{key: "abierto-a", active: true, text: "TXT abierto a", epoch: t, occurrence: 1},
      {key: "abierto-b", active: true, text: "TXT abierto b", epoch: t + 60, occurrence: 1}];
    await avisosMock({historial: cronologia.slice().reverse()}, async () => {
      try {
        await abrir("estado", true);
        const viejo = await until(() => $(".avisos-historial"), "el historial");
        viejo.open = true;
        $$(".avisos-historial .aviso-grupo")[1].open = true;
        await new Promise((r) => setTimeout(r, 50));
        await until(() => $(".avisos-historial") && $(".avisos-historial") !== viejo, "que Estado redibuje la tarjeta", 8000);
        const grupos = $$(".avisos-historial .aviso-grupo");
        assert($(".avisos-historial").open, "el historial se cerró al redibujar");
        assert(!grupos[0].open && grupos[1].open, "los grupos no conservaron lo abierto: " + grupos.map((g) => g.open).join(", "));
      } finally { historialAvisosAbierto = false; gruposAvisosAbiertos.clear(); }
    });
  });

  await test("avisos: sin lectura en h y min con «señal», arranques idénticos en un grupo ×N y Avisos arriba de Salidas", async () => {
    const t = 1760000000;
    const alertas = [{key: "sin-lectura:x/wifi", active: true, text: "X · WiFi senal sin lectura hace 196 min", age_s: 11760, occurrence: 1}];
    const arranque = (i) => ({key: "master-arranque", active: false, text: "El master arrancó a las 01:39", epoch: t + i, occurrence: 0});
    const st = await get("state");
    const prefsKey = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(st.room || "cuarto");
    const prefsAnteriores = localStorage.getItem(prefsKey);
    try {
      localStorage.removeItem(prefsKey);
      await avisosMock({alertas, historial: [arranque(20), arranque(10), arranque(0)]}, async () => {
        await abrir("estado", true);
        await until(() => causaLi("X · WiFi señal sin lectura hace 3 h 16 min"), "el aviso reformateado");
        const grupos = await until(() => { const g = $$(".avisos-historial .aviso-grupo"); return g.length && g; }, "el historial");
        assert(grupos.length === 1 && /×3/.test($("summary", grupos[0]).textContent), "los arranques idénticos no quedaron en un grupo ×3: " + grupos.map((g) => $("summary", g).textContent).join(" | "));
        const ids = $$("#app [data-portada]").map((el) => el.dataset.portada);
        assert(!ids.includes("salidas") || ids.indexOf("avisos") > ids.indexOf("salidas"), "con avisos activos Avisos no queda después de Salidas: " + ids.join(","));
      });
    } finally { if (prefsAnteriores === null) localStorage.removeItem(prefsKey); else localStorage.setItem(prefsKey, prefsAnteriores); }
  });

  await test("avisos: «Limpiar aviso» saca uno y deja el otro", async () => {
    const alertas = [avisosAlerta("sin-senal:a", 1, {text: "TXT primero"}), avisosAlerta("sin-senal:b", 1, {text: "TXT segundo"})];
    await avisosMock({alertas}, async ({posts}) => {
      await abrir("estado", true);
      const fila = await until(() => causaLi("TXT primero"), "fila del primer aviso");
      avisosBoton(fila, "Limpiar aviso").click();
      await until(() => !causaLi("TXT primero") && causaLi("TXT segundo"), "que quede sólo el segundo aviso");
      assert(posts.length === 1, "POST alerts/dismiss: " + posts.length);
      assert(posts[0].body === JSON.stringify({items: [{key: "sin-senal:a", occurrence: 1}]}), "items enviados: " + posts[0].body);
    });
  });

  await test("avisos: «Limpiar avisos de este equipo» no toca otro equipo ni avisos sin device", async () => {
    const devices = [causaEquipo("eq-a", {label: "Equipo A"}), causaEquipo("eq-b", {label: "Equipo B"})];
    const alertas = [
      avisosAlerta("sin-senal:eq-a", 1, {device: "eq-a"}),
      avisosAlerta("sin-lectura:eq-b/temp", 2, {device: "eq-b"}),
      avisosAlerta("x-global", 3, {device: null})
    ];
    await avisosMock({alertas, devices}, async ({posts}) => {
      await abrir("dispositivos", true);
      const boton = await until(() => avisosBotonEquipo("eq-a"), "botón de limpiar del equipo A");
      boton.click();
      await until(() => !avisosBotonEquipo("eq-a"), "que el botón del equipo A salga tras limpiarlo");
      assert(posts.length === 1, "POST alerts/dismiss: " + posts.length);
      assert(posts[0].body === JSON.stringify({items: [{key: "sin-senal:eq-a", occurrence: 1}]}), "items enviados: " + posts[0].body);
      assert(alertas[0].dismissed === true && alertas[1].dismissed === false && alertas[2].dismissed === false, "quedaron marcados: " + alertas.map((a) => a.dismissed).join(","));
    });
  });

  await test("avisos: «Limpiar todos» manda los pintados y deja visible lo que llega después del clic", async () => {
    const alertas = [avisosAlerta("k1", 1, {text: "TXT uno"}), avisosAlerta("k2", 2, {text: "TXT dos"})];
    const alTras = [avisosAlerta("k3", 3, {text: "TXT llego despues"})];
    await avisosMock({alertas, alTras}, async ({posts}) => {
      await abrir("estado", true);
      const boton = await until(() => avisosBoton($(".avisos"), "Limpiar todos"), "botón Limpiar todos");
      boton.click();
      await until(() => causaLi("TXT llego despues") && !causaLi("TXT uno") && !causaLi("TXT dos"), "que quede sólo lo que llegó después");
      assert(posts.length === 1, "POST alerts/dismiss: " + posts.length);
      assert(posts[0].body === JSON.stringify({items: [{key: "k1", occurrence: 1}, {key: "k2", occurrence: 2}]}), "items enviados: " + posts[0].body);
    });
  });

  await test("avisos: un aviso limpiado no se muestra, y con uno visible no dice «Sin avisos»", async () => {
    const alertas = [avisosAlerta("k-off", 1, {text: "TXT ya limpiado", dismissed: true}), avisosAlerta("k-on", 2, {text: "TXT visible"})];
    await avisosMock({alertas}, async ({posts}) => {
      await abrir("estado", true);
      await until(() => causaLi("TXT visible"), "el aviso visible");
      assert(!$(".avisos").textContent.includes("TXT ya limpiado"), "se mostró un aviso limpiado");
      assert($$(".avisos-activos li").length === 1, "filas activas: " + $$(".avisos-activos li").length);
      assert(!$(".avisos .empty"), "dice «Sin avisos» con un aviso visible");
      assert(posts.length === 0, "se mandó un POST al abrir: " + posts.length);
    });
    await avisosMock({alertas: [avisosAlerta("k-off", 1, {text: "TXT ya limpiado 2", dismissed: true})]}, async () => {
      await abrir("estado", true);
      const vacio = await until(() => $(".avisos .empty"), "el vacío de avisos");
      assert(vacio.textContent === "Sin avisos activos.", "vacío: " + vacio.textContent);
      assert(!$(".avisos-activos") && !avisosBoton($(".avisos"), "Limpiar todos"), "hay lista o botón con todo limpiado");
    });
  });

  await test("avisos: un equipo pausado sin rótulo se nombra por display_name", async () => {
    const devices = [causaEquipo("pausa-dn", {label: "", display_name: "Mi nodo", watch_paused: true, watch_pause_until: -1})];
    await avisosMock({devices}, async () => {
      await abrir("estado", true);
      const enlace = await until(() => $$(".avisos-pausados a.causa-aviso").find((a) => a.textContent === "Mi nodo"), "el pausado con su display_name");
      assert(enlace.textContent === "Mi nodo", "nombre: " + enlace.textContent);
    });
  });

  await test("avisos: sin avisos visibles de un equipo, su «Más» no tiene botón de limpiar", async () => {
    const devices = [causaEquipo("eq-a", {label: "Equipo A"}), causaEquipo("eq-b", {label: "Equipo B"})];
    const alertas = [avisosAlerta("x-global", 1, {device: null}), avisosAlerta("sin-senal:eq-b", 2, {device: "eq-b", dismissed: true})];
    await avisosMock({alertas, devices}, async ({posts}) => {
      await abrir("dispositivos", true);
      await until(() => causaTarjeta("eq-a") && causaTarjeta("eq-b"), "las tarjetas de los dos equipos");
      assert(!avisosBotonEquipo("eq-a") && !avisosBotonEquipo("eq-b"), "hay botón de limpiar sin avisos visibles del equipo");
      assert(posts.length === 0, "se mandó un POST al abrir: " + posts.length);
    });
  });
