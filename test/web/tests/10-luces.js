// Luces. Donde el simulador no tiene el campo, el mock lo pone y la pantalla real se prueba aparte.
const plano = (t) => (t || "").replace(/\u00a0/g, " ");
const faseVege = (extra = {}) => ({name: "vege", lights_on: "06:00", light_minutes: 1080, day: {temp: 25, vpd: 1.2}, night: {temp: 20, rh: 60}, ...extra});
const salaBase = (extra = {}) => ({id: "Sala", light_mode: "schedule", on_lux: 300, off_lux: 100, programs: [{zone: 1, slots: ["06:00"]}], leaf_offset: 0, ...extra});
const estadoBase = (light, outputs = []) => ({room: "Sala", time: {valid: true, local: "2026-11-05 12:00:00", epoch: 1}, phase: "vege", light, outputs, sensors: [], controllers: []});
const dimmer = (extraLink = {}) => ({id: "pot", status: "ok", driver: "esphome", settings: [
  {entity: "switch/Escalonar lámparas", name: "Escalonar lámparas", kind: "switch", value: 1},
  {entity: "number/Espera entre lámparas", name: "Espera entre lámparas", kind: "number", value: 60, min: 0.5, max: 120},
  {entity: "number/Rampa luces", name: "Rampa luces", kind: "number", value: 60, min: 0, max: 300}],
  links: [{entity: "switch/Lámparas", key: "pot/lamparas", role: ""}, {entity: "light/Luces dim", key: "pot/dim", role: "luz", ...extraLink}]});
const salidaDim = (on) => ({key: "pot/dim", on, observed: on, manual: false, owner: "", cause: ""});
const getsLuces = ({phases, room, light, outputs, devices, rules} = {}) => ({
  phases: phases || {active: "vege", scheduled: null, phases: [faseVege()]},
  room: room || salaBase(),
  state: estadoBase(light || {state: "on"}, outputs || []),
  devices: {devices: devices || []},
  rules: {rules: rules || []},
});
const conMock = async (gets, fn, alPost) => {
  const posts = [];
  const f0 = window.fetch, confirm0 = window.confirm, ancla0 = anclaHora;
  window.fetch = (u, o) => {
    const url = String(u), i = url.indexOf("/cp/api/");
    const path = i >= 0 ? url.slice(i + 8).split("?")[0] : "";
    if (o && o.method && o.method !== "GET") {
      const body = o.body ? JSON.parse(o.body) : null;
      posts.push({path, body});
      const custom = alPost && alPost(path, body);
      const status = custom && custom.status || 200;
      return Promise.resolve(new Response(JSON.stringify(custom && custom.body || {ok: true}), {status, headers: {"Content-Type": "application/json"}}));
    }
    if (Object.prototype.hasOwnProperty.call(gets, path))
      return Promise.resolve(new Response(JSON.stringify(gets[path]), {status: 200, headers: {"Content-Type": "application/json"}}));
    return f0(u, o);
  };
  try { await fn(posts); }
  finally { window.fetch = f0; window.confirm = confirm0; luzVigente = null; anclaHora = ancla0; pendiente = null; }
};
const abrirLuces = async (gets, fn, alPost) => conMock(gets, async (posts) => { await abrir("luces"); await fn(posts); }, alPost);
const abrirFasesLuz = async (gets, fn, alPost) => conMock(gets, async (posts) => { await abrir("fases"); await fn(posts); }, alPost);
const filaLuz = () => $("[data-fase-editor='vege']");
const horasDe = () => campo(filaLuz(), "Horas de luz");
const nivelDe = () => $("[data-nivel]", filaLuz());

await test("luces Ahora: aplica el nivel temporal de noche sin abrir fases ni guardar su configuración", async () => {
  const gets = getsLuces({
    phases: {active: "vege", phases: [faseVege({light_pct: 75}), {...faseVege(), name: "secado", light_minutes: 0}]},
    light: {state: "off", mode: "schedule", level_pct: null, phase_level_pct: 48, phase_override_pct: null},
    devices: [dimmer()],
  });
  await conMock(gets, async (posts) => {
    await abrir("luces", true);
    const fases = $$("[data-fase-luz]");
    assert(fases.length === 2 && fases.every((fila) => !$("input, select, button", fila)), "Luces volvió a editar un horario");
    const nivel = $("[data-nivel-temporal-pct]");
    assert(nivel.value === "48" && /Desde que prendan/.test($("[data-nivel-temporal]").textContent), "falta el nivel inicial o el aviso nocturno");
    await escribir(nivel, 38);
    await clic($("[data-nivel-temporal] button"));
    await until(() => posts.length === 1 && /^Puesto: 38\s%/.test($("[data-nivel-temporal] [role=status]").textContent), "confirmación del nivel");
    assert(/hasta que se apaguen\./.test($("[data-nivel-temporal] [role=status]").textContent), "no dice hasta cuándo vale");
    assert(posts[0].path === "light/level" && posts[0].body.phase === "vege" && posts[0].body.pct === 38, JSON.stringify(posts));
    assert(plano(fases[0].textContent).includes("75 %") && $(".barra-guardar").hidden, "cambió el ajuste guardado");
    assert(plano($("[data-nivel-temporal] button.ghost").textContent) === "Volver al 48 % de Vegetativo", "el botón no muestra la consigna efectiva de la fase");
    await clic($("[data-nivel-temporal] button.ghost"));
    await until(() => posts.length === 2 && $("[data-nivel-temporal] button.ghost").hidden, "vuelta a la fase");
    assert(posts[1].path === "light/level" && posts[1].body.pct === null, JSON.stringify(posts));
  }, (path, body) => { if (path === "light/level") gets.state.light.phase_override_pct = body.pct; });
});

await test("luces Ahora: con luz continua el nivel temporal vale hasta cambiar de fase", async () => {
  const gets = getsLuces({
    phases: {active: "vege", phases: [faseVege({light_pct: 75, light_minutes: 1440})]},
    light: {state: "on", mode: "schedule", level_pct: 38, phase_level_pct: 75, phase_override_pct: 38},
    devices: [dimmer()],
  });
  await conMock(gets, async () => {
    await abrir("luces", true);
    assert(/hasta cambiar de fase/.test($("[data-nivel-temporal] [role=status]").textContent), "luz continua: promete un apagado que no hay");
  });
});

await test("fases luz: el slider sincroniza en ambos sentidos, valida y marca cambios", async () => {
  const phases = {active: "vege", phases: [faseVege({light_pct: 40})]};
  await abrirFasesLuz(getsLuces({phases, devices: [dimmer()]}), async (posts) => {
    const numero = nivelDe(), slider = $('input[type="range"]', filaLuz());
    assert(slider && slider.min === "1" && slider.max === "100" && slider.step === "1", "falta el slider 1–100");
    assert(slider.value === "40" && !slider.disabled, "no muestra el nivel guardado");
    assert(slider.getBoundingClientRect().height >= 44 && numero.getBoundingClientRect().height >= 44
      && slider.getBoundingClientRect().width >= 100, "control demasiado chico para tocarlo");
    assert(slider.getAttribute("aria-label") && $('label[for="' + numero.id + '"]', filaLuz()), "faltan nombres accesibles");
    await escribir(slider, 63);
    assert(nivelDe() === numero && numero.value === "63" && !$(".barra-guardar").hidden, "slider no actualiza el input original ni vigilar");
    await escribir(numero, 82);
    assert(slider.value === "82", "el número no actualiza el slider");
    for (const malo of [0, 101, 21.5]) {
      await escribir(numero, malo);
      assert(numero.getAttribute("aria-invalid") === "true" && guardarPantalla().disabled && slider.value === "82", "un nivel inválido mueve el slider o permite guardar: " + malo);
    }
    await escribir(slider, 100);
    assert(numero.value === "100" && !numero.hasAttribute("aria-invalid"), "el slider no corrige el error");
    await clic(guardarPantalla());
    await until(() => posts.some((p) => p.path === "phases"), "nivel del slider guardado");
    assert(posts.find((p) => p.path === "phases").body.phases[0].light_pct === 100, "no guarda el nivel elegido");
  });
});

await test("fases luz: el nivel vacío no se inventa y borrar una consigna manda null", async () => {
  await abrirFasesLuz(getsLuces({devices: [dimmer()]}), async (posts) => {
    const slider = $('input[type="range"]', filaLuz());
    assert(slider.disabled && nivelDe().value === "" && slider.closest(".nivel-luz").classList.contains("vacio"), "el vacío aparece como un nivel elegido");
    assert($(".barra-guardar").hidden, "crear el slider ensució el formulario");
    await escribir(horasDe(), 17);
    await clic(guardarPantalla());
    const cambio = await until(() => posts.find((p) => p.path === "phases"), "horas guardadas");
    assert(cambio.body.phases[0].light_minutes === 1020 && !("light_pct" in cambio.body.phases[0]), "vacío inventa light_pct");
  });
  const phases = {active: "vege", phases: [faseVege({light_pct: 40})]};
  await abrirFasesLuz(getsLuces({phases, devices: [dimmer()]}), async (posts) => {
    await escribir(nivelDe(), "");
    assert($('input[type="range"]', filaLuz()).disabled, "el vacío dejó el slider habilitado");
    await clic(guardarPantalla());
    const cambio = await until(() => posts.find((p) => p.path === "phases"), "nivel quitado");
    assert(cambio.body.phases[0].light_pct === null, "borrar no mandó null");
  });
});

await test("luces: resumen legible y enlace directo a la fase en un ancho de 390 px", async () => {
  const fase = faseVege({name: "Prueba / %", light_pct: 48});
  const gets = getsLuces({phases: {active: "vege", phases: [faseVege(), fase]}, devices: [dimmer()]});
  await abrirLuces(gets, async (posts) => {
    const resumen = $$("[data-fase-luz]").find((el) => el.dataset.faseLuz === fase.name);
    const enlace = resumen.matches("a") ? resumen : $("a", resumen);
    const txtResumen = plano(resumen.textContent);
    assert(/06:00/.test(txtResumen) && /18 h de luz/.test(txtResumen) && /al 48 %/.test(txtResumen), "faltan hora, horas o nivel: " + txtResumen);
    assert(!resumen.querySelector("input, select, button"), "el resumen contiene un editor");
    assert(resumen.getBoundingClientRect().right <= innerWidth && document.documentElement.scrollWidth <= innerWidth, "desborda el celular");
    assert(enlace.getAttribute("href") === "#fases/" + encodeURIComponent(fase.name) + "/horas-luz", "el enlace perdió el nombre de fase");
    await clic(enlace);
    const editor = await until(() => $$("[data-fase-editor]").find((el) => el.dataset.faseEditor === fase.name), "editor enlazado");
    await until(() => editor.open && editor.classList.contains("resaltado") && document.activeElement === $("[data-campo=horas-luz]", editor), "abrió y enfocó el horario de destino");
    assert(posts.length === 0, "seguir el enlace escribió en el master");
  });
});

await test("luces: la pantalla carga, está en el menú y con el master real dice quién manda", async () => {
  await abrir("luces");
  assert($("#seccion").textContent === "Luces", "título: " + $("#seccion").textContent);
  assert($("[data-luces-modo]") && $("[data-fase-luz]"), "faltan el modo o una fase");
  assert($$("#nav a").some((a) => a.getAttribute("href") === "#luces"), "Luces no está en el menú");
  const quien = await until(() => { const q = $("[data-quien]"); return q && !q.hidden && q.textContent.trim() ? q : null; }, "el master manda level_source y la pantalla no dice quién manda");
  assert(quien.textContent.trim() !== "", "quién manda vacío");
});

await test("luces: el modo sensor avisa, deja el horario a la vista y el POST de la sala conserva los programas", async () => {
  const room = salaBase({id: "floracion", leaf_offset: -2, programs_by_phase: true, phase_programs: {}});
  await abrirLuces(getsLuces({room}), async (posts) => {
    await elegir($("[data-luces-modo]"), "sensor");
    const nota = $("[data-sensor-nota]");
    assert(nota && !nota.hidden && nota.textContent.startsWith("No va a haber horario ni riego programado. Los programas y los objetivos se conservan. Los umbrales de lux van en esta misma tarjeta.") && !$("a[href='#ajustes']", nota), "nota: " + (nota && nota.textContent));
    const resumen = $("[data-fase-luz]");
    assert(visible(resumen) && /06:00/.test(plano(resumen.textContent)) && /18 h de luz/.test(plano(resumen.textContent)) && !$("input", resumen), "en sensor se perdió el resumen de horario");
    await clic(guardarPantalla());
    await until(() => posts.some((p) => p.path === "room"), "POST room");
    const body = posts.find((p) => p.path === "room").body;
    assert(body.light_mode === "sensor" && body.id === room.id, "cambió el id de la sala");
    assert(Object.keys(body).sort().join() === "id,light_mode,off_lux,on_lux", "Luces reenvió algo que no es de su tarjeta: " + Object.keys(body).join());
    assert(!posts.some((p) => p.path === "phases"), "en sensor se mandaron las fases");
  });
});

await test("luces: los lux se piden sólo con sensor; con horario no se ven", async () => {
  await abrirLuces(getsLuces({room: salaBase()}), async () => {
    const card = $("[data-luces-modo]").closest(".card");
    card.open = true; // Modo va plegado: se abre antes de mirar los lux
    const hayLux = () => $$("label", card).some((l) => /lux/.test(l.textContent) && visible(l));
    assert(!hayLux(), "con horario se ven los lux");
    await elegir($("[data-luces-modo]"), "sensor");
    assert(hayLux() && campo(card, "Prende con lux ≥") && campo(card, "Apaga con lux ≤"), "con sensor no se piden los lux");
  });
});

await test("luces: con sensor, un lux vacío o apagar mayor que prender bloquea Guardar y dice cuál falta", async () => {
  await abrirLuces(getsLuces({room: salaBase()}), async (posts) => {
    await elegir($("[data-luces-modo]"), "sensor");
    const card = $("[data-luces-modo]").closest(".card"), on = campo(card, "Prende con lux ≥"), off = campo(card, "Apaga con lux ≤"), guardar = guardarPantalla();
    await escribir(on, "");
    assert(guardar.disabled && card.textContent.includes("Falta el lux para prender"), "un lux que prende vacío no bloquea Guardar o no lo dice");
    await escribir(on, 100);
    await escribir(off, 200);
    assert(guardar.disabled && card.textContent.includes("el de apagar tiene que ser menor que el de prender"), "apagar mayor que prender no bloquea Guardar");
    await clic(guardar);
    assert(!posts.some((p) => p.path === "room"), "se mandaron umbrales invertidos");
    await escribir(off, 50);
    assert(!guardar.disabled, "umbrales válidos bloqueados");
  });
});

await test("luces: el POST de la sala manda los lux de la tarjeta con sensor", async () => {
  await abrirLuces(getsLuces({room: salaBase()}), async (posts) => {
    await elegir($("[data-luces-modo]"), "sensor");
    const card = $("[data-luces-modo]").closest(".card");
    await escribir(campo(card, "Prende con lux ≥"), 250);
    await escribir(campo(card, "Apaga con lux ≤"), 80);
    await clic(guardarPantalla());
    await until(() => posts.some((p) => p.path === "room"), "POST room");
    const body = posts.find((p) => p.path === "room").body;
    assert(body.on_lux === 250 && body.off_lux === 80, "lux en el POST: " + body.on_lux + " / " + body.off_lux);
  });
});

await test("luces: quién manda es la fase, manual, atajo o regla; OFF gana y preparando se dice", async () => {
  const casos = [["manual", "Manual"], ["atajo", "Atajo"], ["regla", "Regla"], ["fase", "Prendidas al 40 %"]];
  for (const [source, texto] of casos) {
    await abrirLuces(getsLuces({devices: [dimmer()], light: {state: "on", level_pct: 40, level_source: source}, outputs: [salidaDim(true)]}), async () => {
      assert(!$("[data-quien]").hidden && plano($("[data-quien]").textContent).includes(texto) && !/apagadas/.test($("[data-quien]").textContent), source + ": " + $("[data-quien]").textContent);
    });
  }
  await abrirLuces(getsLuces({devices: [dimmer()], light: {state: "off", level_pct: 40, level_source: "fase"}, outputs: [salidaDim(false)]}), async () => {
    assert($("[data-quien]").textContent === "Apagadas" && !/La fase/.test($("[data-quien]").textContent), "OFF no ganó: " + $("[data-quien]").textContent);
  });
  await abrirLuces(getsLuces({devices: [dimmer()], light: {state: "on", level_source: "fase", power: {preparing: true}}, outputs: [salidaDim(false)]}), async () => {
    assert(!$("[data-preparando]").hidden && $("[data-preparando]").textContent === "Preparando luces" && $("[data-quien]").hidden, "preparando: " + $("[data-quien]").textContent);
  });
});

await test("luces: el adelanto es 3 veces la espera, 0 sin escalonar, y no asume 180 si no la conoce", async () => {
  await abrirLuces(getsLuces({devices: [dimmer()], room: salaBase({light_power_key: "pot/lamparas"})}), async () => {
    const esp = $("[data-ajuste='number/Espera entre lámparas']");
    const adelanto = () => plano($("[data-adelanto]").textContent);
    await escribir(esp, 0.5);
    assert(adelanto() === "Prende la alimentación 1,5 s antes que las lámparas.", "0,5: " + adelanto());
    await escribir(esp, 60);
    assert(adelanto() === "Prende la alimentación 180 s antes que las lámparas.", "60: " + adelanto());
    await escribir(esp, 120);
    assert(adelanto() === "Prende la alimentación 360 s antes que las lámparas.", "120: " + adelanto());
    const esc = $("[data-ajuste='switch/Escalonar lámparas']");
    esc.checked = false; esc.dispatchEvent(new Event("change", {bubbles: true}));
    await sleep(30);
    assert(adelanto() === "La alimentación prende junto con las lámparas.", "sin escalonar: " + adelanto());
  });
  const sinEspera = dimmer();
  sinEspera.settings = sinEspera.settings.filter((s) => s.name !== "Espera entre lámparas");
  await abrirLuces(getsLuces({devices: [sinEspera], room: salaBase({light_power_key: "pot/lamparas"})}), async () => {
    assert(!$("[data-adelanto-desconocido]").hidden && !/Prende la alimentación/.test($("[data-adelanto]").textContent) && !/\b180\b/.test($("[data-adelanto]").textContent), "asumió 180: " + $("[data-adelanto]").textContent);
  });
  await abrirLuces(getsLuces({devices: [dimmer()], room: salaBase({light_power_key: "pot/lamparas"}), light: {state: "on", power: {advance_unknown: true}}}), async () => {
    assert(!$("[data-adelanto-desconocido]").hidden && $("[data-adelanto]").textContent === "", "advance_unknown no tapó el cálculo: " + $("[data-adelanto]").textContent);
  });
  await abrirLuces(getsLuces({devices: [dimmer()], room: salaBase({light_power_key: "pot/lamparas"}), light: {state: "on", power: {advance_s: 7}}}), async () => {
    assert(plano($("[data-adelanto]").textContent) === "Prende la alimentación 7 s antes que las lámparas." && $("[data-adelanto-desconocido]").hidden, "advance_s: " + $("[data-adelanto]").textContent);
  });
});

await test("luces: «Lámparas una por una» aparece con el firmware nuevo y destildar una manda sólo ese ajuste al nodo", async () => {
  await abrirLuces(getsLuces({devices: [dimmer()], room: salaBase({light_power_key: "pot/lamparas"})}), async () => {
    assert(!$("[data-lamparas-una]"), "sin «Salida N en Lámparas» (firmware viejo) apareció la tarjeta");
  });
  const nuevo = dimmer();
  for (const n of [1, 2, 3, 4]) nuevo.settings.push({entity: "switch/Salida " + n + " en Lámparas", name: "Salida " + n + " en Lámparas", kind: "switch", value: 1});
  await abrirLuces(getsLuces({devices: [nuevo], room: salaBase({light_power_key: "pot/lamparas"})}), async (posts) => {
    const tarjeta = $("[data-lamparas-una]");
    const casillas = tarjeta ? $$("input[type=checkbox]", tarjeta) : [];
    assert(casillas.length === 4 && casillas.every((c) => c.checked), "faltan las cuatro lámparas tildadas: " + tarjeta?.textContent);
    assert(/Lámpara 2 · CH2/.test(tarjeta.textContent), "rótulo de la lámpara: " + tarjeta.textContent);
    assert(!/en Lámparas/.test($$(".card").find((c) => /Alimentación y dimmer/.test(c.textContent))?.textContent || ""), "la tarjeta de alimentación repite los ajustes por lámpara");
    const dos = $("[data-ajuste='switch/Salida 2 en Lámparas']", tarjeta);
    dos.checked = false; dos.dispatchEvent(new Event("change", {bubbles: true}));
    await clic(guardarPantalla());
    await until(() => posts.some((x) => x.path === "devices/setting"), "no mandó el ajuste: " + JSON.stringify(posts));
    const ajustes = posts.filter((x) => x.path === "devices/setting").map((x) => x.body);
    assert(ajustes.length === 1 && ajustes[0].device === "pot" && ajustes[0].entity === "switch/Salida 2 en Lámparas" && ajustes[0].value === 0, "ajustes mandados: " + JSON.stringify(ajustes));
  });
});

await test("luces: cortar pide confirmación y reanudar la saca", async () => {
  const gets = getsLuces({room: salaBase({light_power_key: "pot/lamparas"})});
  await abrirLuces(gets, async (posts) => {
    assert(!$("[data-cortar]").hidden && $("[data-reanudar]").hidden, "sólo corresponde Cortar");
    await clic($("[data-cortar]"));
    const panel = await until(() => $("[data-confirmar]"), "la confirmación del corte");
    await clic($("button.ghost", panel));
    await sleep(80);
    assert(!posts.length, "cancelar el corte igual mandó: " + JSON.stringify(posts));
  });
  await abrirLuces(gets, async (posts) => {
    await clic($("[data-cortar]"));
    const panel = await until(() => $("[data-confirmar]"), "la confirmación del corte");
    await clic($("button.danger", panel));
    await until(() => posts.some((p) => p.path === "light/maintenance" && p.body.on === true), "no cortó: " + JSON.stringify(posts));
  });
  gets.state.light.power = {key: "pot/lamparas", maintenance: true};
  await abrirLuces(gets, async (posts) => {
    assert($("[data-cortar]").hidden && !$("[data-reanudar]").hidden, "sólo corresponde Reanudar durante mantenimiento");
    await clic($("[data-reanudar]"));
    await until(() => posts.some((p) => p.path === "light/maintenance" && p.body.on === false), "no reanudó: " + JSON.stringify(posts));
  });
});

await test("luces: en Operar la alimentación se corta con confirmación y el dimmer en mantenimiento no muestra minutos", async () => {
  const posts = [];
  const f0 = window.fetch;
  window.fetch = (u, o) => {
    if (o && o.method === "POST" && String(u).includes("/cp/api/light/maintenance")) {
      posts.push(JSON.parse(o.body));
      return Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}}));
    }
    return f0(u, o);
  };
  const nodos = [];
  const poner = (o) => { const n = manualControls(o, async () => {}, []); document.body.append(n); nodos.push(n); return n; };
  try {
    luzVigente = {power: {key: "pot/lamparas", maintenance: false}};
    const alimento = poner({key: "pot/lamparas", on: true, observed: true, manual: true, owner: "manual", cause: ""});
    // El corte indefinido es una acción propia, distinta del apagado por 30 min.
    const cortar = $$("button", alimento).find((b) => b.textContent === "Cortar alimentación (mantenimiento)");
    assert(cortar && $$("button", alimento).some((b) => b.textContent === "Apagar por 30 min"), "la alimentación no separa corte y apagado temporal: " + alimento.textContent);
    await clic(cortar);
    await until(() => visible($("[data-corte-panel]", alimento)), "Cortar no abrió el panel de confirmación");
    await clic($$("button", $("[data-corte-panel]", alimento)).find((b) => b.textContent === "Confirmar corte"));
    await until(() => posts.some((p) => p.on === true), "Operar no cortó");
    nodos.forEach((n) => n.remove()); nodos.length = 0; posts.length = 0;
    luzVigente = {power: {key: "pot/lamparas", maintenance: true}};
    const dim = poner({key: "pot/dim", on: false, observed: false, manual: false, dimmable: true, owner: "", cause: ""});
    assert(dim.textContent.includes("Alimentación cortada (mantenimiento) · Tocar Reanudar") && !campo(dim, "Minutos"), "el dimmer en corte: " + dim.textContent);
    await clic($$("button", dim).find((b) => b.textContent === "Reanudar"));
    await until(() => posts.some((p) => p.on === false), "el dimmer no reanudó");
    dim.remove();
    const omitido = poner({key: "pot/dim", on: false, observed: false, manual: false, owner: "", cause: ""});
    assert(!omitido.textContent.includes("Alimentación cortada (mantenimiento)"), "dimmable omitido se tomó como true");
    omitido.remove();
    luzVigente = {state: "on"};
    const normal = poner({key: "x/luz", on: false, observed: false, manual: false, owner: "", cause: ""});
    assert(/detiene el automático/.test(normal.textContent) && !/alimentación/.test(normal.textContent), "sin clave de alimentación el OFF cambió");
  } finally {
    nodos.forEach((n) => n.remove());
    window.fetch = f0; luzVigente = null;
  }
});

await test("luces: la regla que prende esa clave se deshabilita al confirmar; si se cancela o falla, no se guarda nada", async () => {
  const key = "pot/lamparas";
  const luz = (id, output, on = true) => ({id, name: id, enabled: true, when: {kind: "light", light: "on", offset_min: -5}, do: [{kind: "switch", output, on}]});
  const rules = [luz("lamparas-antes-del-dia", key), luz("fuga-de-luz", key, false), luz("otra-salida", "pot/otra"),
    {id: "calor", name: "Calor", enabled: true, when: {kind: "sensor", key: "clima/temp"}, do: [{kind: "switch", output: key, on: true}]}];
  const gets = getsLuces({rules, devices: [dimmer()]});
  const elegirClave = async () => { await elegir($("[data-alimentacion]"), key); };
  await abrirLuces(gets, async (posts) => {
    await elegirClave();
    await clic(guardarPantalla());
    const panel = await until(() => $("[data-confirmar]"), "la confirmación de la regla");
    await clic($("button.danger", panel));
    await until(() => posts.some((p) => p.path === "room"), "no guardó la sala: " + JSON.stringify(posts.map((p) => p.path)));
    const reg = posts.find((p) => p.path === "rules");
    assert(posts[0].path === "rules" && reg.body.rules.find((r) => r.id === "lamparas-antes-del-dia").enabled === false, "no deshabilitó la duplicada");
    assert(reg.body.rules.find((r) => r.id === "fuga-de-luz").enabled === true, "deshabilitó la que apaga");
    assert(reg.body.rules.find((r) => r.id === "otra-salida").enabled === true, "tocó la regla de otra salida");
    assert(reg.body.rules.find((r) => r.id === "calor").enabled === true, "tocó una regla que no es de luz");
    assert(posts.find((p) => p.path === "room").body.light_power_key === key, "no guardó la clave");
  });
  await abrirLuces(gets, async (posts) => {
    await elegirClave();
    await escribir($("[data-ajuste='number/Rampa luces']"), 25);
    await clic(guardarPantalla());
    const panel = await until(() => $("[data-confirmar]"), "la confirmación de la regla");
    assert(posts.length === 0, "escribió en un nodo antes de confirmar");
    await clic($("button.ghost", panel));
    await until(() => $$(".toast").some((t) => /No se guardó/.test(t.textContent)), "cancelar no avisó");
    assert(!posts.length && !$(".barra-guardar").hidden, "cancelar guardó o limpió la barra: " + JSON.stringify(posts));
  });
  await abrirLuces(gets, async (posts) => {
    await elegirClave();
    await clic(guardarPantalla());
    const panel = await until(() => $("[data-confirmar]"), "la confirmación de la regla");
    await clic($("button.danger", panel));
    await until(() => posts.some((p) => p.path === "rules"), "no intentó la regla");
    await sleep(80);
    assert(!posts.some((p) => p.path === "room"), "con la regla fallida igual guardó la sala");
  }, (path) => path === "rules" ? {status: 500, body: {error: "fallo"}} : null);
});

await test("luces: cambiar sólo la alimentación no vuelve atrás el modo ni los lux que otro cambió con la pantalla abierta", async () => {
  const gets = getsLuces({devices: [dimmer()]});
  await abrirLuces(gets, async (posts) => {
    Object.assign(gets.room, {light_mode: "sensor", on_lux: 500, off_lux: 200});
    await elegir($("[data-alimentacion]"), "pot/lamparas");
    await clic(guardarPantalla());
    await until(() => posts.some((p) => p.path === "room"), "POST room");
    const body = posts.find((p) => p.path === "room").body;
    assert(body.light_power_key === "pot/lamparas" && body.light_mode === "sensor" && body.on_lux === 500 && body.off_lux === 200,
      "volvió atrás el modo o los lux: " + JSON.stringify(body));
    await until(() => !pendiente?.(), "la pantalla quedó con cambios sin guardar");
  });
});

await test("luces: un fallo parcial identifica el ajuste aplicado y reintenta sólo el pendiente", async () => {
  const gets = getsLuces({devices: [dimmer()]});
  let falla = true;
  await abrirLuces(gets, async (posts) => {
    await escribir($("[data-ajuste='number/Rampa luces']"), 25);
    await elegir($("[data-luces-modo]"), "sensor");
    await clic(guardarPantalla());
    const aviso = await until(() => $(".barra-guardar .error-guardar"), "aviso de guardado parcial");
    assert(aviso.textContent.includes("Pedido al nodo: pot · Rampa luces") && aviso.textContent.includes("Rechazado: ajustes de la sala"),
      "el aviso no identifica el pedido aceptado y lo rechazado: " + aviso.textContent);
    assert(posts.map((p) => p.path).join() === "devices/setting,room" && pendiente(), "el fallo limpió los cambios");
    falla = false;
    await clic(guardarPantalla());
    await until(() => posts.length === 3 && posts.at(-1).path === "room", "reintentar sólo la sala");
  }, (path) => path === "room" && falla ? {status: 400, body: {error: "rechazado"}} : null);
});

await test("luces: conserva la regla deshabilitada si la alimentación quedó aplicada en memoria", async () => {
  const clave = "pot/lamparas";
  const regla = {id: "lamparas-antes-del-dia", enabled: true, when: {kind: "light"},
    do: [{kind: "switch", output: clave, on: true}]};
  const gets = getsLuces({devices: [dimmer()], rules: [regla]});
  let falla = true;
  await abrirLuces(gets, async (posts) => {
    await elegir($("[data-alimentacion]"), clave);
    await clic(guardarPantalla());
    const panel = await until(() => $("[data-confirmar]"), "confirmación de la regla");
    await clic($("button.danger", panel));
    const aviso = await until(() => $(".barra-guardar .error-guardar"), "aviso de persistencia");
    assert(aviso.textContent.includes("Aplicado, pero no se pudo guardar room") && aviso.classList.contains("warn"), "el aviso ocultó que la alimentación ya está en uso: " + aviso.textContent);
    assert(posts.map((p) => p.path).join() === "rules,room" && gets.rules.rules[0].enabled === false,
      "reactivó una regla que competiría con la alimentación en uso");
    assert(pendiente(), "la sala dejó de estar pendiente");
    falla = false;
    await clic(guardarPantalla());
    await until(() => posts.length === 3 && posts.at(-1).path === "room" && !pendiente?.(), "guardó la sala sin volver a escribir la regla");
  }, (path, body) => {
    if (path === "rules") gets.rules.rules = body.rules;
    if (path === "room") {
      Object.assign(gets.room, body);
      if (falla) return {status: 500, body: {error: "Aplicado, pero no se pudo guardar room: rige hasta que el master reinicie"}};
    }
  });
});

await test("fases luz: 0 h y 24 h se guardan en minutos, y 0 h lo dice", async () => {
  await abrirFasesLuz(getsLuces(), async (posts) => {
    await escribir(horasDe(), 0);
    assert(/Sin luz programada en esta fase/.test(filaLuz().textContent), "falta la nota de 0 h");
    await clic(guardarPantalla());
    await until(() => posts.some((p) => p.path === "phases"), "no guardó 0 h");
    assert(posts.find((p) => p.path === "phases").body.phases[0].light_minutes === 0, "0 h no quedó en 0 minutos");
  });
  await abrirFasesLuz(getsLuces(), async (posts) => {
    const referencia = campo(filaLuz(), "Prenden a las").value;
    await escribir(horasDe(), 24);
    assert(guardarPantalla().disabled, "24 h se pueden guardar sin confirmación");
    await clic($("[data-continuous-light]", filaLuz()));
    assert(campo(filaLuz(), "Referencia diaria").value === referencia, "luz continua pisó la referencia diaria");
    assert(/Luz continua/.test(filaLuz().textContent), "falta la nota de luz continua");
    await clic(guardarPantalla());
    await until(() => posts.some((p) => p.path === "phases"), "no guardó 24 h");
    assert(posts.find((p) => p.path === "phases").body.phases[0].light_minutes === 1440, "24 h no quedó en 1440");
  });
});

await test("luces: un light/ sin dimmable sigue siendo regulable; dimmable false no", async () => {
  await abrirLuces(getsLuces({devices: [dimmer()]}), async () => {
    assert($("[data-aviso-regulable]").hidden, "sin el campo dimmable el nivel quedó inactivo");
  });
  await abrirLuces(getsLuces({devices: [dimmer({dimmable: false})]}), async () => {
    assert(!$("[data-aviso-regulable]").hidden, "dimmable false dejó cambiar el nivel");
  });
});

await test("fases luz: sin light_pct ni clave, guardar las horas no inventa esos campos", async () => {
  await abrirFasesLuz(getsLuces(), async (posts) => {
    await escribir(horasDe(), 17);
    await clic(guardarPantalla());
    await until(() => posts.some((p) => p.path === "phases"), "no guardó las horas");
    const body = posts.find((p) => p.path === "phases").body;
    assert(body.phases.every((p) => !("light_pct" in p)) && !posts.some((p) => p.path === "room"), "inventó nivel o clave: " + JSON.stringify(posts));
  });
});

await test("luces: confirmar Potencia no preselecciona Lámparas ni Luces dim y ya no ofrece la tilde de propuesta", async () => {
  const base = {id: "potencia1", label: "", host: "192.0.2.20", port: 80, driver: "esphome", status: "confirmed", kind: "potencia",
    user: "admin", auth: true, silent: false, last_seen_age_s: 2, units: {}, links: [], settings: [], firmware: {project: "canopilot.potencia", version: "1", built: 1}};
  const sensorLuz = {id: "clima", driver: "esphome", status: "confirmed", room: "Sala",
    links: [{entity: "sensor/Luz", key: "clima/lux", role: ""}]};
  const abrirPot = async (seen) => {
    const card = deviceCard({...base, seen}, {id: "Sala", prime_s: []}, () => {}, {devices: [sensorLuz]});
    document.body.append(card);
    await clic($("[data-configurar-salidas]", card));
    return card;
  };
  const tarjetas = [];
  try {
    const card = await abrirPot(["switch/Lámparas", "light/Luces dim"]);
    tarjetas.push(card);
    const sel = (e) => $(`[data-salida="${e}"]`, card);
    assert(sel("switch/Lámparas").value === "" && sel("light/Luces dim").value === "", "la propuesta preseleccionó");
    // El bloque Luz de la Potencia reemplaza la tilde «Usar Lámparas como alimentación…».
    assert(!$("[data-propuesta-luces]", card), "sigue la propuesta de luces");
  } finally { tarjetas.forEach((t) => t.remove()); }
});

await test("luces: «Automática» nombra el grupo que usa el master y «Ninguna» se guarda aparte", async () => {
  await abrirLuces(getsLuces({devices: [dimmer()], light: {state: "off", power: {auto_key: "pot/lamparas"}}}), async (posts) => {
    const sel = $("[data-alimentacion]");
    assert(sel.value === "", "no arrancó en Automática: " + sel.value);
    const auto = sel.querySelector("option[value='']");
    assert(/^Automática: \S/.test(auto.textContent) && !/undefined|si hay uno/.test(auto.textContent), "la opción automática: " + auto.textContent);
    await elegir(sel, "-");
    await clic(guardarPantalla());
    const room = await until(() => posts.find((p) => p.path === "room"), "no guardó la sala: " + JSON.stringify(posts.map((p) => p.path)));
    assert(room.body.light_power_key === null && room.body.light_power_auto === false, "guardó " + JSON.stringify(room.body));
  });
  await abrirLuces(getsLuces({devices: [dimmer()], room: salaBase({light_power_auto: false})}), async (posts) => {
    const sel = $("[data-alimentacion]");
    assert(sel.value === "-", "«Ninguna» guardada no se ve: " + sel.value);
    await elegir(sel, "");
    await clic(guardarPantalla());
    const room = await until(() => posts.find((p) => p.path === "room"), "no guardó la sala");
    assert(room.body.light_power_key === null && room.body.light_power_auto === true, "guardó " + JSON.stringify(room.body));
  });
});
