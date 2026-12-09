// Regar 1 min se frena si el nodo no responde o el máximo está en 0. Abrir y cerrar no se dicen «Regando».
const devRiego = (settings = []) => ({devices: [{id: "riego", driver: "esphome", status: "ok", settings, last_seen_age_s: 2,
  links: [{key: "riego/zona1", role: "zona1", entity: "switch/Zona 1"}]}]});
// Con la preparación de la zona a la vista, el máximo (y su motivo si está en 0) se dice ahí una sola vez.
// La preparación la publica el master: se simula coherente con el equipo de cada test.
const zonasMaxCero = {pump: null, pressure_switch: false,
  zones: [{zone: 1, valve: "riego/zona1", device: "riego", max_s: 0, flow_ml_min: 0, missing: ["max_zero"], ready: false}]};

await test("riego: abrir la zona no dice que esta regando, y el nodo mudo no cuenta", async () => {
  await conEstado((fx) => {
    fx.devices = {silent: ["riego"]};
    fx.irrigation = {...fx.irrigation, running: true, zone: 1, stage: "valve_open", remaining_s: 20, minutes: 1, queue: []};
    fx.outputs = [{key: "riego/zona1", on: true, observed: false, manual: false}];
  }, async () => {
    const etapa = await until(() => $("[data-etapa-riego]"), "la etapa");
    assert(etapa.textContent.includes("Abriendo zona"), "no dice que abre: " + etapa.textContent);
    assert(!/Regando/.test(etapa.textContent), "dice que riega mientras abre: " + etapa.textContent);
    assert(!$(".zonas-regando"), "marco la zona como regando con el nodo mudo");
    const boton = $("button.regar-ya", $('[data-riego="ahora"]'));
    assert(boton && boton.disabled, "Regar quedo habilitado con el nodo mudo");
    assert($("[data-bloqueo-regar]").textContent.includes("sin respuesta"), "falta el motivo: " + $("[data-bloqueo-regar]").textContent);
  }, "riego", {devices: devRiego()});
});

await test("riego: cerrar la zona no dice que esta regando", async () => {
  await conEstado((fx) => {
    fx.devices = {silent: []};
    fx.irrigation = {...fx.irrigation, running: true, zone: 1, stage: "valve_closed", remaining_s: 20, minutes: 1, queue: []};
    fx.outputs = [{key: "riego/zona1", on: false, observed: false, manual: false}];
  }, async () => {
    const etapa = await until(() => $("[data-etapa-riego]"), "la etapa");
    assert(etapa.textContent.includes("Cerrando zona"), "no dice que cierra: " + etapa.textContent);
    assert(!/Regando/.test(etapa.textContent), "dice que riega mientras cierra: " + etapa.textContent);
  }, "riego", {devices: devRiego()});
});

await test("riego: Regar 1 min se frena si la zona max abierta esta en 0", async () => {
  await conEstado((fx) => {
    fx.devices = {silent: []};
    fx.irrigation = {...fx.irrigation, running: false, queue: []};
    fx.outputs = [{key: "riego/zona1", on: false, observed: false, manual: false}];
  }, async () => {
    const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta");
    const boton = $("button.regar-ya", ahora);
    assert(boton && boton.disabled, "Regar 1 min quedo habilitado con el maximo en 0");
    assert(!/sin respuesta/.test(ahora.textContent), "el 0 se frena por mudez: " + ahora.textContent);
    const prep = $("[data-preparacion-zona]", ahora)?.textContent || "";
    assert(/Falta subir el máximo, está en 0\s?s/.test(prep) && /Máximo: 0\s?s/.test(prep), "falta el motivo: " + prep);
  }, "riego", {devices: devRiego([{name: "Zona max abierta", entity: "number/zona_max", value: 0}]), zones: zonasMaxCero});
});

const devZona = (id, valor) => ({id, driver: "esphome", status: "ok", last_seen_age_s: 2,
  settings: [{name: "Zona max abierta", entity: "number/zona_max", value: valor}],
  links: [{key: id + "/zona1", role: "zona1", entity: "switch/Zona 1"}]});

await test("riego: Regar se bloquea con prueba, corrida, cola o atajo", async () => {
  const ms0 = STATE_MS;
  STATE_MS = 80;
  try {
    await conEstado((fx) => {
      fx.devices = {silent: []};
      fx.outputs = [{key: "riego/zona1", on: false, observed: false, manual: false}];
      fx.irrigation = {...(fx.irrigation || {}), running: false, zone: 1, stage: "idle", remaining_s: null, queue: [], test: {kind: "zone", zone: 1, remaining_s: 10}, outputs: ["riego/zona1"]};
      fx.shortcut = {active: false, actions: []};
    }, async (fx) => {
      const tarjeta = () => $('[data-riego="ahora"]');
      const ver = async (que, listo) => until(() => {
        const card = tarjeta();
        return card && listo(card) ? card : null;
      }, que, 4000);
      const regarDe = (card) => $("button.regar-ya", card);
      const motivoDe = (card) => $("[data-bloqueo-regar]", card);
      const bloqueado = (card, re) => {
        const boton = regarDe(card), motivo = motivoDe(card);
        return boton && boton.disabled && motivo && !motivo.hidden && re.test(motivo.textContent) && !/no riega/.test(card.textContent);
      };
      await ver("el bloqueo por prueba", (card) => bloqueado(card, /prueba en curso/));
      fx.irrigation.test = null;
      fx.irrigation.running = true;
      fx.irrigation.stage = "pumping";
      fx.irrigation.remaining_s = 90;
      await ver("el bloqueo por corrida", (card) => bloqueado(card, /riego en curso/) && $("button", card) && [...card.querySelectorAll("button")].some((b) => b.textContent === "Pausar"));
      fx.irrigation.running = false;
      fx.irrigation.stage = "idle";
      fx.irrigation.confirmed = true;
      fx.irrigation.queue = [{zone: 1, minutes: 1}];
      // Distingue la cola: con trabajos en cola y nada corriendo dice «En cola», no «Riego detenido».
      await ver("el bloqueo por cola", (card) => /En cola/.test(card.textContent) && bloqueado(card, /riego en curso/) && ![...card.querySelectorAll("button")].some((b) => b.textContent === "Pausar"));
      fx.irrigation.queue = [];
      fx.shortcut = {active: true, actions: [{target: "riego", do: "off"}]};
      await ver("el bloqueo por atajo", (card) => bloqueado(card, /atajo/) && !/riego en curso/.test((motivoDe(card) || {}).textContent || ""));
      fx.shortcut = {active: false, actions: []};
      const libre = await ver("Regar habilitado", (card) => {
        const boton = regarDe(card), motivo = motivoDe(card);
        return boton && !boton.disabled && motivo && motivo.hidden;
      });
      assert(!/no riega/.test(libre.textContent), "al liberar aparecio el maximo 0: " + libre.textContent);
    }, "riego", {devices: devRiego([{name: "Zona max abierta", entity: "number/zona_max", value: 300}])});
  } finally { STATE_MS = ms0; }
});

await test("riego: Ahora usa la valvula que publica el master", async () => {
  await conEstado((fx) => {
    fx.devices = {silent: []};
    fx.outputs = [{key: "riego/zona1", on: false, observed: false, manual: false}, {key: "riego2/zona1", on: false, observed: false, manual: false}];
    fx.irrigation = {...(fx.irrigation || {}), running: false, queue: [], test: null, outputs: ["riego/zona1"]};
    fx.shortcut = {active: false, actions: []};
  }, async () => {
    const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta");
    const boton = $("button.regar-ya", ahora);
    const aviso = $('[data-prep="maximo"]', ahora);
    assert(boton && boton.disabled, "Regar quedo habilitado: gano el maximo del otro equipo");
    assert(!/sin respuesta/.test(ahora.textContent), "el 0 se frena por mudez: " + ahora.textContent);
    assert(aviso && /Máximo: 0\s?s/.test(aviso.textContent), "falta el aviso de 0 s: " + (aviso && aviso.textContent));
    const enlace = $("a", aviso || ahora);
    const equipo = enlace && new URLSearchParams(enlace.getAttribute("href").split("?")[1] || "").get("equipo");
    assert(equipo === "riego", "Cambiar maximo no va a la valvula publicada: " + (enlace && enlace.getAttribute("href")));
  }, "riego", {devices: {devices: [devZona("riego", 0), devZona("riego2", 300)]}, zones: zonasMaxCero});
});

await test("riego: con foco en Cantidad el equipo que vuelve mudo bloquea sin pisar lo escrito", async () => {
  const ms0 = STATE_MS;
  STATE_MS = 80;
  try {
    await conEstado((fx) => {
      fx.devices = {silent: []};
      fx.outputs = [{key: "riego/zona1", on: false, observed: false, manual: false}];
      fx.irrigation = {...(fx.irrigation || {}), running: false, queue: [], test: null, outputs: ["riego/zona1"]};
      fx.shortcut = {active: false, actions: []};
    }, async (fx) => {
      const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta");
      const cant = campo(ahora, "Cantidad");
      assert(cant, "falta Cantidad");
      cant.focus();
      await escribir(cant, "3");  // dentro del máximo de la zona de la sala (300 s): 7 min ya lo bloquea el tope
      assert(!($("button.regar-ya", ahora) || {}).disabled, "Regar arranco bloqueado");
      fx.devices.silent = ["riego"];
      await until(() => {
        const boton = $("button.regar-ya", ahora);
        const motivo = $("[data-bloqueo-regar]", ahora);
        return boton && boton.disabled && motivo && !motivo.hidden && /sin respuesta/.test(motivo.textContent);
      }, "el bloqueo con el foco en Cantidad", 4000);
      assert(document.activeElement === cant, "perdio el foco");
      assert(cant.value === "3", "piso lo escrito: " + cant.value);
      assert(!/no riega/.test(ahora.textContent), "la mudez se dijo como maximo 0: " + ahora.textContent);
    }, "riego", {devices: devRiego([{name: "Zona max abierta", entity: "number/zona_max", value: 300}])});
  } finally { STATE_MS = ms0; }
});
