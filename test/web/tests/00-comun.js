// Tests de la web dentro de la página real (celular de 390 px, sala de sim/cuarto.sh). Lo corre test/web/run.mjs,
// que arma la fuente con este trozo, los elegidos y 99-fin.js: una expresión async que devuelve [{name, ok, error}].
// Lo visual se mira a ojo con sim/vivo.sh; acá van la carga de cada pantalla y los flujos.
(async () => {
  const out = [];
  // El navegador del arnés guarda el localStorage de cada origen entre corridas: una preferencia que dejó una
  // corrida cortada (una tarjeta oculta de la portada, por ejemplo) no puede decidir los tests de la siguiente.
  try { localStorage.clear(); } catch (e) { /* sin almacenamiento no hay nada heredado */ }
  const only = window.__filtro || "";
  // Tanda de sim/web_test.sh: armar.mjs anota en trozoActual el trozo que corre y sólo pasan los de __tramo.
  let trozoActual = "";
  const tramoTanda = window.__tramo || null;
  const test = async (name, fn) => {
    if (only && !only.split("|").some((f) => name.includes(f))) return;  // varios filtros: "a|b"
    if (tramoTanda && !tramoTanda.includes(trozoActual)) return;
    try { await enviarPreferencias(); await fn(); await enviarPreferencias(); out.push({name, ok: true}); } catch (e) { out.push({name, ok: false, error: String((e && e.message) || e)}); }
  };
  const $ = (s, r = document) => r.querySelector(s);
  const $$ = (s, r = document) => [...r.querySelectorAll(s)];
  const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
  const assert = (cond, msg) => { if (!cond) throw new Error(msg); };
  const until = async (fn, what, ms = 6000) => {
    const t0 = Date.now();
    for (;;) {
      const v = await fn();
      if (v) return v;
      if (Date.now() - t0 > ms) throw new Error("timeout esperando " + what);
      await sleep(40);
    }
  };
  const visible = (el) => {
    if (!el?.isConnected) return false;
    for (let p = el.parentElement; p; p = p.parentElement) {
      if (p.tagName === "DETAILS" && !p.open && !p.querySelector(":scope > summary")?.contains(el)) return false;
    }
    const r = el.getBoundingClientRect();
    return r.width > 0 && r.height > 0 && getComputedStyle(el).visibility !== "hidden";
  };
  const post = async (path, body) => (await fetch("/cp/api/" + path, {method: "POST", headers: {"Content-Type": "application/json"}, body: JSON.stringify(body)})).json();
  const get = async (path) => (await fetch("/cp/api/" + path)).json();
  // Guardar una clave nueva recarga la página para entrar con ella (api.js): acá recargar cortaría la corrida. Se cuenta,
  // se anota si había cambios sin guardar (el navegador preguntaría antes de salir) y se sigue como si se hubiera
  // entrado de nuevo.
  window.__recargasParaEntrar = 0;
  const recargaDeArnes = () => {
    window.__recargasParaEntrar++;
    window.__sinGuardarAlRecargar = !!pendiente?.();
    sinSesion = false;
    pintarSinSesion();
  };
  recargarParaEntrar = recargaDeArnes;
  // Configuración de los ambientes sin «today»: ese conteo lo suma el master solo, minuto a minuto.
  const configAmbientes = (controllers) => JSON.stringify(controllers.map(({today, ...c}) => c));
  // Las vistas del gráfico viven en el master real: un test que las toca deja la lista como estaba.
  const conVistas = async (fn) => {
    const antes = (await get("views")).views || [];
    try { return await fn(); } finally { await post("views", {views: antes}); }
  };
  // Abre una pantalla y espera a que termine de dibujarse (la pantalla arranca con "Cargando …").
  const abrirEditores = () => $$("#app details.editor, #app details.avanzado").forEach((d) => { d.open = true; });
  const abrir = async (pantalla, plegado = false) => {
    const marca = document.createElement("i");
    marca.id = "marca-test";
    $("#app").replaceChildren(marca);
    pendiente = null;  // un editor sucio de un test anterior no frena la navegación del arnés
    if (location.hash === "#" + pantalla) go(); else location.hash = "#" + pantalla;
    await until(() => !$("#marca-test") && !$(".cargando") && $("#app").children.length, "que dibuje " + pantalla);
    assert(!$("#app").textContent.includes("No responde el master"), "falló la carga de " + pantalla + ": " + $("#app").textContent);
    if (!plegado) {
      if (pantalla === "reglas") abrirEditores();
      if (pantalla === "dispositivos") $$("#app details.equipo, #app .editar-equipo, #app .device-references").forEach((d) => { d.open = true; });
      if (pantalla === "ajustes") $$("#app details.ajustes-seccion").forEach((d) => { d.open = true; });
      if (pantalla === "fases") {
        const activa = $$("#app details.fase").find((d) => $(".cab .pill", d)?.textContent === "Activa");
        if (activa) activa.open = true;
        $("#app [data-abrir-alta-fase]")?.click();
      }
    }  // Los tests de campos abren su editor; los de entrada usan abrir(pantalla, true).
    await sleep(80);
  };
  const clic = async (el) => { el.click(); await sleep(60); };
  const escribir = async (el, v) => { el.value = String(v); el.dispatchEvent(new Event("input", {bubbles: true})); await sleep(30); };
  const nuevaTarea = async () => {
    const b = $$("[data-saved-tasks] button").find((b) => b.textContent === "Nueva tarea");
    if (b) await clic(b);
    await until(() => $(".tareas-editor") && visible($(".tareas-editor")), "el editor de tarea abierto");
  };
  // Dibuja Estado con el /state del master modificado por mod(fx): así se prueba lo que el simulador tarda horas en dar
  // (las 24 h de uso) o no da nunca (sensores viejos). El resto de la API sigue siendo la real.
  const conEstado = async (mod, fn, pantalla = "estado", override = {}) => {
    const fx = JSON.parse(JSON.stringify(await get("state")));
    mod(fx);
    pedidoRiego = null; // un pedido de riego aceptado por un test no bloquea al siguiente
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/state")
      ? Promise.resolve(new Response(JSON.stringify(fx), {status: 200, headers: {"Content-Type": "application/json"}}))
      : override.alerts && String(u).endsWith("/cp/api/alerts")
        ? Promise.resolve(new Response(JSON.stringify(override.alerts)))
      : override.rules && String(u).endsWith("/cp/api/rules")
        ? Promise.resolve(new Response(JSON.stringify(override.rules)))
      : override.devices && String(u).endsWith("/cp/api/devices")
        ? Promise.resolve(new Response(JSON.stringify(override.devices), {status: 200, headers: {"Content-Type": "application/json"}}))
        : override.archivo && String(u).endsWith("/cp/api/cycle/archive")
          ? Promise.resolve(new Response(JSON.stringify(override.archivo), {status: 200, headers: {"Content-Type": "application/json"}}))
        : override.phases && String(u).endsWith("/cp/api/phases")
          ? Promise.resolve(new Response(JSON.stringify(override.phases)))
          : override.controllers && String(u).endsWith("/cp/api/controllers")
            ? Promise.resolve(new Response(JSON.stringify(override.controllers)))
            // La preparación de las zonas, coherente con los equipos simulados (si no, la da el master del arnés).
            : override.zones && String(u).endsWith("/cp/api/irrigation/zones")
              ? Promise.resolve(new Response(JSON.stringify(override.zones), {status: 200, headers: {"Content-Type": "application/json"}}))
            : String(u).endsWith("/cp/api/irrigation/programs") && !o?.method
              ? Promise.resolve(new Response(JSON.stringify(override.programs || {zones: []}), {status: 200, headers: {"Content-Type": "application/json"}}))
              : f0(u, o);
    try { await abrir(pantalla); await fn(fx); } finally { window.fetch = f0; }
  };
  // Los POST de activar fase se capturan y se responden vacíos: el master no cambia desde los tests de ciclo.
  const conActivar = async (fn) => {
    const enviados = [], f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/phases/activate") && o?.method === "POST"
      ? (enviados.push(JSON.parse(o.body)), Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}})))
      : f0(u, o);
    try { await fn(enviados); } finally { window.fetch = f0; }
  };
  const atajosDePrueba = () => [
    {id: "presencia", name: "Estoy en la sala", minutes: 15, actions: [{target: "co2", do: "off"}]},
    {id: "fumigar", name: "Fumigar", minutes: 30, actions: ["co2", "extractor", "ventilador", "luz"].map((target) => ({target, do: "off"}))}
  ];
  // API aislada: cada caso conserva su config/snapshot y registra todos los POST. No altera el master del arnés.
  const conAtajos = async (fn, opciones = {}) => {
    const clonar = (x) => JSON.parse(JSON.stringify(x)), state = clonar(await get("state"));
    state.shortcut = opciones.activo || {active: false, id: "", name: "", until_epoch: 0, remaining_s: 0, actions: []};
    const roles = ["luz", "extractor", "ventilador", "deshumidificador", "humidificador", "calefactor", "bomba", "zona1", "co2_valvula", "aire"];
    const devices = opciones.devices || [{id: "atajo", driver: "esphome", links: roles.map((role) => ({key: "atajo/" + role, role,
      entity: (role === "luz" && opciones.brillo !== false ? "light/" : "switch/") + role}))}];
    state.outputs = devices.flatMap((d) => d.links.map((l) => ({key: l.key, on: false, observed: false, manual: false,
      manual_remaining_s: null, owner: "", cause: "", dimmable: l.role === "luz" && opciones.brillo !== false})));
    const ctx = {state, config: clonar(opciones.shortcuts || atajosDePrueba()), posts: [], errorOrden: null, errorGuardar: null, errorPersistir: null, retenerOrden: false, contestadas: 0};
    const f0 = window.fetch;
    window.fetch = async (u, o = {}) => {
      const path = String(u).split("/cp/api/")[1], body = o.body ? JSON.parse(o.body) : null;
      const respuesta = (x, status = 200) => Promise.resolve(new Response(JSON.stringify(x), {status}));
      if (path === "state") return respuesta(state);
      if (path === "devices") return respuesta({devices});
      if (path === "controllers") return respuesta({controllers: opciones.controllers || []});
      if (path === "shortcuts") {
        if (o.method === "POST") {
          ctx.posts.push({path, body});
          if (ctx.errorGuardar) return respuesta({error: ctx.errorGuardar}, 503);
          ctx.config = clonar(body.shortcuts);
        }
        return respuesta({shortcuts: ctx.config});
      }
      if (path === "shortcut" || path === "shortcut/stop") {
        ctx.posts.push({path, body});
        // Más que la espera fija de clic(): un test que no espere la respuesta (ordenAtajo) falla siempre, no sólo con la
        // PC cargada.
        await sleep(150);
        ctx.contestadas++;
        if (ctx.errorOrden) return respuesta({error: ctx.errorOrden}, 409);
        if (path === "shortcut/stop") state.shortcut = {active: false, actions: [], remaining_s: 0};
        else {
          const elegido = ctx.config.find((a) => a.id === body.id);
          state.shortcut = {...clonar(elegido), active: true, remaining_s: elegido.minutes * 60, until_epoch: state.time.epoch + elegido.minutes * 60};
        }
        if (ctx.errorPersistir) return respuesta({error: ctx.errorPersistir}, 503);
        if (ctx.retenerOrden) return new Promise((resolve) => { ctx.soltarOrden = () => resolve(new Response('{"ok":true}')); });
        return respuesta({ok: true});
      }
      return f0(u, o);
    };
    try { await fn(ctx); } finally { clearInterval(timer); timer = null; window.fetch = f0; pendiente = null; }
  };
  const botonAtajo = (id) => $('[data-shortcut="' + id + '"]');
  // Un clic que lanza o para un atajo: sigue cuando la orden tuvo respuesta y la fila se redibujó.
  const ordenAtajo = async (ctx, el) => {
    const n = ctx.contestadas;
    el.click();
    await until(() => ctx.contestadas > n && $$(".atajos > button").every((b) => !b.disabled), "que termine la orden del atajo");
  };
  const editorAtajo = (id) => $('[data-shortcut-editor="' + id + '"]');
  const cambiarAtajo = async (el, value) => { await escribir(el, value); el.dispatchEvent(new Event("change", {bubbles: true})); await sleep(30); };

  // Helpers usados desde más de un trozo (antes vivían en NN-tema.js). Así cada trozo corre con 00-comun y 99-fin.
  const guardarPantalla = () => $("#app > .barra-guardar button");
  const altaParaTest = (rotulo) => $$("#app > details.alta-editor > summary").find((s) => s.textContent === rotulo);
  const agregarParaTest = async (rotulo) => {
    const summary = altaParaTest(rotulo); assert(summary, "falta la tarjeta " + rotulo);
    const alta = summary.parentElement;
    if (!alta.open) await clic(summary);
    await until(() => $(".added", alta), "el editor de " + rotulo);
  };
  const tarjeta = (titulo) => $$("#app [data-device-id]").find((c) => c.dataset.deviceId === titulo || nombreClave(c.dataset.deviceId).toLowerCase() === titulo.toLowerCase()) || $$("#app .card:not(.alta-editor)").find((c) => { const h2 = $("h2", c); return h2 && h2.textContent.toLowerCase() === nombreClave(titulo).toLowerCase(); });
  // Más mediciones arranca plegada: los tests de lecturas la abren antes de leer.
  const sensoresAbiertos = () => { const t = tarjeta("Más mediciones"); if (t) t.open = true; return t; };
  // Las salidas son plegables: se abre antes de devolverla, para que se pueda leer lo de adentro.
  const salida = (key) => { const d = $$("#app details.salida").find((x) => x.dataset.key === key); if (d) { d.open = true; for (let p = d.parentElement; p; p = p.parentElement) if (p.tagName === "DETAILS") p.open = true; } return d && d.parentElement; };
  const PANTALLAS = ["estado", "dispositivos", "fases", "controladores", "reglas", "graficos", "ajustes"];
  // CO₂: la métrica sale de sensores/controladores, nunca del nombre de una salida.
  const sinCo2 = (fx) => {
    fx.sensors = fx.sensors.filter((s) => !s.key.endsWith("/co2"));
    fx.controllers = fx.controllers.filter((c) => c.variable !== "co2");
    fx.shortcut = {active: false, actions: []};
  };
  const co2Vivo = (extra = {}) => ({id: "gas", variable: "co2", value: 812.4, target: 1000, active: true, no_data: false, why: "demand", ...extra});
  const control = (id) => { const c = $$("#app .card[data-control]").find((x) => x.dataset.control === id); if (c) { const e = $("details.editor", c), a = $("details.avanzado", c); if (e) e.open = true; if (a) a.open = true; } return c; };
  const campo = (raiz, etiqueta, n = 0) => { const l = $$("label", raiz).filter((x) => x.firstChild?.textContent.toLowerCase() === etiqueta.toLowerCase())[n]; return l && l.nextElementSibling; };
  const opciones = (sel) => [...sel.options].map((o) => o.value);
  const conReglas = async (reglas, fn) => {
    const antes = await get("rules");
    const r = await post("rules", {rules: [...antes.rules, ...reglas]});
    assert(r.ok, "no se guardó la regla de prueba: " + r.error);
    try { await fn(); } finally { await post("rules", antes); }
  };
  // Para probar sólo el editor con salidas inventadas (que el master ya no acepta al guardar): la lista de reglas
  // se simula en el GET y el master no se toca.
  const conReglasSimuladas = async (reglas, fn) => {
    const antes = await get("rules");
    const lista = JSON.stringify({...antes, rules: [...antes.rules, ...reglas]});
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/rules") && (!o || !o.method || o.method === "GET")
      ? Promise.resolve(new Response(lista, {status: 200, headers: {"Content-Type": "application/json"}}))
      : f0(u, o);
    try { await fn(); } finally { window.fetch = f0; }
  };
  // GET simulados por ruta (sólo las que se nombran; el resto sigue al master). Para pantallas con listas inventadas.
  const conGets = async (mapa, fn) => {
    const f0 = window.fetch;
    window.fetch = (u, o) => {
      const ruta = Object.keys(mapa).find((p) => String(u).endsWith("/cp/api/" + p));
      return ruta && (!o || !o.method || o.method === "GET")
        ? Promise.resolve(new Response(JSON.stringify(mapa[ruta]), {status: 200, headers: {"Content-Type": "application/json"}}))
        : f0(u, o);
    };
    try { await fn(); } finally { window.fetch = f0; }
  };
  const REGLA = {id: "prueba", name: "", enabled: true,
    when: {kind: "sensor", key: "clima/temp", compare: "above", value: 28, sustain_min: 5},
    if: [{kind: "sensor", key: "clima/rh", compare: "above", value: 70}, {kind: "phase", phase: "vege"}, {kind: "device", output: "potencia/aire", on: true}],
    do: [{kind: "target", controller: "hr", phase: "vege", day: 55, night: 55}, {kind: "rule", rule: "aviso_calor", on: false},
      {kind: "ir", output: "potencia/aire", mode: "cool", temp: 24}, {kind: "switch", output: "potencia/deshumidificador", on: true, minutes: 0}]};
  const reglaCard = () => tarjeta("prueba");
  // ---- flujos: elegir fuente, crear virtual, regla, renombrar ----
  const guardar = async () => { pintarPendiente(); guardarPantalla().click(); await sleep(500); };
  // ---- unidades por sufijo y estados del controlador en castellano ----
  const fila = (card, texto) => $$(".list > div", card).find((d) => d.innerText.includes(texto));
  // ---- probar Telegram ----
  // El simulador acelerado no sale a internet: el endpoint de Telegram se simula, y con él lo que contesta Telegram.
  // respuestas: lo que devuelve GET /telegram en cada consulta (la última se repite); prueba: {status, body} del POST.
  // extra: otras rutas POST de Telegram (telegram/buscar, telegram/webhook, telegram/elegir) con su {status, body}; cada
  // llamada queda en llamadas[ruta] con su cuerpo.
  const conTelegram = async (respuestas, prueba, fn, pantalla = "ajustes", extra = {}) => {
    const f0 = window.fetch, llamadas = {prueba: 0, consultas: 0};
    const json = (status, cuerpo) => Promise.resolve(new Response(JSON.stringify(cuerpo), {status, headers: {"Content-Type": "application/json"}}));
    window.fetch = (u, o) => {
      const ruta = Object.keys(extra).find((r) => String(u).endsWith("/cp/api/" + r));
      if (ruta) { (llamadas[ruta] = llamadas[ruta] || []).push(o && o.body ? JSON.parse(o.body) : null); return json(extra[ruta].status, extra[ruta].body); }
      if (String(u).endsWith("/cp/api/telegram/test")) { llamadas.prueba++; llamadas.cuerpo = o && o.body; return json(prueba.status, prueba.body); }
      if (String(u).endsWith("/cp/api/telegram")) {
        const r = respuestas[Math.min(llamadas.consultas++, respuestas.length - 1)];
        return r.status ? json(r.status, r.body) : json(200, r);
      }
      return f0(u, o);
    };
    const t0 = TG_MS;
    TG_MS = 40;
    try { await abrir(pantalla); await fn(llamadas); } finally { window.fetch = f0; TG_MS = t0; }
  };
  const probar = () => $$("button", tarjeta("Avisos")).find((b) => b.textContent === "Guardar y probar");
  // ---- virtuales: renombrar arrastra a quienes lo usan (el servidor recibe "renames") y los errores se leen tal cual ----
  const guardarVirtuales = () => { pintarPendiente(); return guardarPantalla(); };
  // ---- Gráficos y detalles de Reglas ----
  // GET /history se simula con lo que pida cada test, anclado a la hora real del master (state.time.epoch). responder({hours, to, keys})
  // devuelve {status, body}; la API real de history tiene buckets de hours*10 s y omite los vacíos.
  const conHistoria = async (responder, fn, pantalla = "graficos", api = {}, {seleccionInicial = false} = {}) => {
    const st = await get("state");
    const f0 = window.fetch, pedidos = [];
    window.fetch = (u, o) => {
      const s = String(u);
      if(o&&o.method==="POST")return f0(u,o);
      const url=new URL(s,location.href),path=url.pathname.split("/cp/api/")[1]||"";
      const exact=Object.keys(api).find(k=>k.includes("?")&&path===k.split("?")[0]&&url.search==="?"+k.split("?")[1]);
      const catalogRoute = path === "data" && Object.keys(api).includes("data?from/to") &&
        url.searchParams.has("from") && url.searchParams.has("to")
        ? "data?from/to" : Object.keys(api).find((key) => !key.includes("?") && path === key);
      const route = exact || catalogRoute;
      if (route) {
        const value = api[route](st, url);
        const response = (body) => new Response(JSON.stringify(body),
          {status: 200, headers: {"Content-Type": "application/json"}});
        return value && typeof value.then === "function"
          ? value.then(response) : Promise.resolve(response(value));
      }
      if(!s.includes("/cp/api/history?"))return f0(u,o);
      const q = url.searchParams;
      const hours = q.has("hours") ? Number(q.get("hours")) : null;
      const request = {
        keys: q.get("keys"), hours,
        from: q.has("from") ? Number(q.get("from")) : st.time.epoch - hours * 3600,
        to: q.has("to") ? Number(q.get("to")) : st.time.epoch,
        explicit: q.has("from") || q.has("to"), stats: q.get("stats")
      };
      pedidos.push(request);const r=responder({...request,keys:(request.keys||"").split(",")});
      if(r&&r.promise&&typeof r.promise.then==="function")return r.promise.then(x=>new Response(JSON.stringify(x.body),{status:x.status||200,headers:{"Content-Type":"application/json"}}));
      return Promise.resolve(new Response(JSON.stringify(r.body),{status:r.status||200,headers:{"Content-Type":"application/json"}}));
    };
    try {
      if (pantalla.startsWith("graficos")) {
        const estadoFixture = await limpiarGrafico();
        if (!seleccionInicial) {
          // Los tests de historial ejercitan con T y HR elegidas; los de apertura usan la selección inicial real.
          const salida = (estadoFixture.outputs || []).find((o) => !o.climate && !esSalidaDeIluminacion(o, null, estadoFixture.light?.power?.key));
          graficosApp.sesion.cuarto = estadoFixture.room || "cuarto";
          graficosApp.sesion.seleccion = {puntos: ["clima"], keys: ["clima/temp", "clima/rh"], eventos: salida ? [salida.key] : [], proyectada: null};
        }
      }
      await abrir(pantalla);
      await fn(pedidos, st);
    } finally { window.fetch = f0; }
  };
  const base = (p) => ({hours: p.hours, from: p.to - p.hours * 3600, to: p.to, bucket_s: p.hours * 10});
  const puntos = (p, f, sin = () => false) => Array.from({length: 360}, (_, i) => i).filter((i) => !sin(i)).map((i) => [p.to - p.hours * 3600 + i * p.hours * 10, f(i)]);
  const completa = (p) => ({body: {...base(p), events: [], series: {
    "clima/temp": puntos(p, (i) => 24 + Math.sin(i / 30) * 2), "clima/rh": puntos(p, (i) => 55 + Math.cos(i / 20) * 5), "clima/vpd": puntos(p, (i) => 1.3 + Math.sin(i / 25) * 0.2)}}});
  // El gráfico es un solo SVG: una franja por variable (g.franja[data-variable]) y un carril por evento (g.carril-u[data-evento]).
  const franjas = () => $$("svg.grafico-u g.franja");
  const panel = (nombre) => franjas().find((g) => $(".gu-titulo", g).textContent.startsWith(nombre));
  const franja = (variable) => $(`svg.grafico-u g.franja[data-variable="${variable}"]`);
  const carril = (id) => $(`svg.grafico-u g.carril-u[data-evento="${CSS.escape(id)}"]`);
  const hastaGrafico = (n = 3) => until(() => franjas().length === n, "que dibuje las " + n + " franjas");
  // Lo elegido en Gráficos dura en la página y queda como la última de la sala: cada test arranca de lo elegido por defecto.
  const limpiarGrafico = async () => {
    const st = await get("state"), room = st.room || "cuarto", pref = leerPreferencias(room);
    if (pref.ultima) { pref.ultima = null; escribirPreferencias(room, pref); }
    generation++; clearInterval(timer);  // si Gráficos sigue abierto, su refresco no dibuja con la selección en null
    const sesionGraficos = graficosApp.sesion; sesionGraficos.seleccion = null; sesionGraficos.cursor = null;  // el cursor de otro test haría que el encabezado diga su hora en vez de «ahora»
    return st;
  };
  // Selector de Gráficos: una curva es un chip por variable × punto (button.chip-u[data-senal][data-punto]); lo elegido va en aria-pressed.
  const elegido = (el) => el?.getAttribute("aria-pressed") === "true";
  const chipSenal = (k) => $(`button.chip-u[data-senal="${CSS.escape(k)}"]`);
  // Los puntos que ofrece el selector, sin repetir (cada punto tiene un chip por variable que mide).
  const puntosSelector = () => [...new Set($$("button.chip-u[data-punto]").map((b) => b.dataset.punto))];
  // Un punto repetido dentro de la misma variable (fila) es un duplicado de verdad.
  const chipsRepetidos = () => $$(".fila-sel[data-variable]").flatMap((f) => {
    const ps = $$("button.chip-u[data-punto]", f).map((b) => b.dataset.punto);
    return ps.filter((p, i) => ps.indexOf(p) !== i).map((p) => f.dataset.variable + ":" + p);
  });
  // Deja elegidos exactamente esos eventos tocando los chips; cada toque rehace el selector, así que se vuelve a buscar.
  const elegirEventos = async (ids) => {
    for (let i = 0; i < 40; i++) {
      const b = $$("button.chip-u[data-evento]").find((x) => elegido(x) !== ids.includes(x.dataset.evento));
      if (!b) return;
      await clic(b);
    }
    throw new Error("no se pudo elegir evento: " + ids);
  };
  // Deja elegidos exactamente esos puntos: prende todos los chips de cada uno y apaga todos los de los demás.
  // Prende primero (la selección no queda vacía en el medio) sin pasar el tope de puntos de la app; si no entra, apaga antes.
  const TOPE_PUNTOS_GRAFICO = 4;
  const elegirPuntos = async (ids) => {
    for (let i = 0; i < 80; i++) {
      const chips = $$("button.chip-u[data-punto]"), activos = new Set(chips.filter(elegido).map((b) => b.dataset.punto));
      const b = chips.find((x) => !elegido(x) && ids.includes(x.dataset.punto) && (activos.has(x.dataset.punto) || activos.size < TOPE_PUNTOS_GRAFICO))
        || chips.find((x) => elegido(x) && !ids.includes(x.dataset.punto));
      if (!b) return;
      await clic(b);
    }
    throw new Error("no se pudo elegir punto: " + ids);
  };
  const FASES = [{name: "vege", lights_on: "06:00", light_minutes: 1080, day: {temp: 25, vpd: 1.1, derived_rh: 65}, night: {temp: 21, vpd: 0.9, derived_rh: 64}},
    {name: "flora", lights_on: "06:00", light_minutes: 720, day: {temp: 25, vpd: 1.6, derived_rh: 49}, night: {temp: 20, vpd: 1.2, derived_rh: 49}}];
  const CTRL = (id, variable, extra) => ({id, variable, enabled: true, band: 0.2, source: {op: "single", points: ["clima"]}, targets: [], outputs: [{role: "deshumidificador", direction: "raises"}], ...extra});
  const contextosDeEventos = (p, fases, controles, eventos) => {
    const evs = eventos(p), cambiosFase = evs.filter((e) => e[1] === "fase").sort((a, b) => a[0] - b[0]);
    const fase0 = (fases || []).find((x) => x.name === "vege") || (fases || [])[0];
    const snapshot = (at, fase, prendidas = true) => ({at, utc_offset_s: 0,
      phase: {...fase, lights_on: "00:00", light_minutes: prendidas ? 1440 : 0}, controllers: controles});
    const contexts = cambiosFase.length ? cambiosFase.map((e) => {
      const fase = (fases || []).find((x) => x.name === e[2]);
      return fase ? snapshot(e[0], fase) : null;
    }).filter(Boolean) : fase0 ? [snapshot(p.from, fase0)] : [];
    for (const e of evs.filter((x) => x[1] === "luz").sort((a, b) => a[0] - b[0])) {
      const fase = (fases || []).find((x) => x.name === (contexts[contexts.length - 1]?.phase.name || fase0?.name)) || fase0;
      if (fase) contexts.push(snapshot(e[0], fase, e[2] === "prendida"));
    }
    return contexts.sort((a, b) => a.at - b.at);
  };
  const conObjetivos = (fases, controles, eventos, fn, estado = {}) => conHistoria((p) => { const r = completa(p); r.body.events = eventos(p); r.body.contexts = contextosDeEventos(p, fases, controles, eventos); return r; }, fn, "graficos",
    {phases: () => ({active: "vege", phases: fases}), controllers: () => ({controllers: controles}), state: (st) => ({...st, phase: "vege", light: {...st.light, state: "on"}, ...estado})});
  const DIA_NOCHE = (p) => [[p.to - 30000, "luz", "apagada", "luz:horario", "event", null], [p.to - 10000, "luz", "prendida", "luz:horario", "event", null]];
  const conOrdenes = async (fn, pantalla = "estado") => {
    const f0 = window.fetch, llamadas = [];
    window.fetch = (u, o) => {
      if (!o?.method && String(u).endsWith("/cp/api/irrigation/programs")) return Promise.resolve(new Response('{"zones":[]}', {status: 200, headers: {"Content-Type": "application/json"}}));
      if (o?.method === "POST" && /\/cp\/api\/(manual|auto|irrigate(?:\/(?:stop|pause|resume))?)$/.test(String(u))) {
        llamadas.push({path: String(u).split("/cp/api/")[1], body: JSON.parse(o.body)});
        return Promise.resolve(new Response('{"ok":true}'));
      }
      return f0(u, o);
    };
    try { await abrir(pantalla); await fn(llamadas); } finally { window.fetch = f0; $$(".toast").forEach((t) => t.remove()); }
  };
  // El helper de órdenes existente se prueba aislado: no se monta dentro de Estado.
  const conPanelesManualesParaTest = async (keys, fn) => {
    const caja = h("div", {class: "card", "data-manual-fixture": ""});
    document.body.append(caja);
    const draw = async () => {
      const [st, {devices}] = await Promise.all([get("state"), get("devices")]);
      const co2 = new Set(devices.flatMap((d) => d.links.filter((l) => l.role === "co2_valvula").map((l) => l.key)));
      // El motivo por el que el gas no abre sale de salidasConRoles, con el estado entero, como en Control y Equipos.
      const conRoles = new Map(salidasConRoles(st, devices).outputs.map((o) => [o.key, o]));
      const validadores = [];
      caja.replaceChildren(...keys.map((key) => {
        const o = st.outputs.find((o) => o.key === key); assert(o, "el fixture no publica " + key);
        const gasBloqueo = co2.has(key) ? conRoles.get(key).gasBloqueo : "";
        return h("div", {"data-manual-test-output": key}, manualControls({...o, co2: co2.has(key), gasBloqueo}, draw, validadores));
      }));
      $$("details.campos-manual", caja).forEach((d) => { d.open = true; });
      validadores.forEach((v) => v.refresh());
    };
    const panelDe = (key) => $$("[data-manual-test-output]", caja).find((el) => el.dataset.manualTestOutput === key);
    try { await draw(); await fn(panelDe); } finally { caja.remove(); }
  };
  // Pantalla Riego sobre fixture propio. No usa conRiego: esa función se define más abajo y aquí daría TDZ.
  const salidaRiegoParaTest = (key) => ({key, climate: false, on: false, observed: false, manual: false, manual_cmd: null,
    manual_remaining_s: null, owner: "base", cause: "", since_s: 2});
  const conRiegoOrdenes = (fn, mod = () => {}) => conEstado((fx) => {
    fx.outputs = fx.outputs.filter((o) => !o.key.startsWith("riego/")).concat(["riego/bomba", "riego/zona1", "riego/zona2"].map(salidaRiegoParaTest));
    mod(fx);
  }, () => conOrdenes(fn, "riego"), "riego", {devices: {devices: [{id: "riego", kind: "riego", driver: "esphome", host: "192.0.2.3", status: "ok",
    last_seen_age_s: 2, rssi_dbm: -50, settings: [], seen: ["switch/Bomba", "switch/Zona 1", "switch/Zona 2"],
    links: [{entity: "switch/Bomba", key: "riego/bomba", role: "bomba"}, {entity: "switch/Zona 1", key: "riego/zona1", role: "zona1"}, {entity: "switch/Zona 2", key: "riego/zona2", role: "zona2"}]}], retained: []}});
  // ---- Equipos > Avanzado: ajustes del nodo (number), validación y cebado ----
  const ajuste = (card, etiqueta) => {
    const input = campo(card, etiqueta);
    assert(input, "no hay el ajuste " + etiqueta);
    const sub = input.closest(".sub");
    const poner = async (v) => { input.value = String(v); input.dispatchEvent(new Event("input")); await sleep(30); };
    const msg = input._nota;
    return {input, poner, msg, btn: $$("button", sub).find((b) => b.textContent === "Guardar"), err: () => !msg.hidden && !msg.classList.contains("warn"), warn: () => !msg.hidden && msg.classList.contains("warn")};
  };
  const valorNodo = async (dev, entidad) => (await get("devices")).devices.find((d) => d.id === dev).settings.find((s) => s.entity === entidad).value;
  const habilitarMqttParaTest = async (card) => {
    const toggle = $("input[type=checkbox]", card);
    if (!toggle.checked) await clic(toggle);
    const host = campo(card, "Broker (host o IP)");
    if (!host.value.trim()) await escribir(host, "broker-prueba.example.invalid");
  };
  const elegir = async (sel, v) => { sel.value = v; sel.dispatchEvent(new Event("change", {bubbles: true})); await sleep(30); };
  const conAvanzado = async (equipo, fn) => {
    await abrir("dispositivos");
    const card = tarjeta(equipo);
    assert(card, "no hay equipo " + equipo);
    const av = $("details.avanzado", card);
    assert(av, equipo + " no tiene Avanzado");
    av.open = true;
    await fn(card, av);
  };
  const conProteccionesRiego = async (fn) => {
    await abrir("riego-config/instalacion", true);
    const card = await until(() => $('[data-riego="ajustes"] [data-device-id="riego"]'), "ajustes del equipo de riego");
    $("details.avanzado", card).open = true;
    await fn(card);
  };
  const calibrar = {entity: "button/Calibrar CO2", name: "Calibrar CO2", value: null, unit: null, min: null, max: null, step: null, config: true, kind: "button"};
  // ---- VPD/HR por franja, detalles de la web y validación en línea ----
  const boton = (raiz, texto) => $$("button", raiz).find((b) => b.dataset.modo === texto || b.textContent === texto);
  const conFases = async (fn) => {
    const antes = await get("phases");
    try { await fn(); } finally { await post("phases", antes); }
  };
  // Fixtures de API para probar presentación y órdenes sin modificar la sala real.
  const conDiseno = async (fn) => {
    pedidoRiego = null; // un pedido de riego aceptado por un test no bloquea al siguiente
    const endpoints = ["state", "room", "settings", "telegram", "phases", "controllers", "rules", "virtuals", "devices", "data"];
    const respuestas = await Promise.all(endpoints.map(get));
    const data = Object.fromEntries(endpoints.map((k, i) => [k, JSON.parse(JSON.stringify(respuestas[i]))]));
    const salida = (key, extra = {}) => ({key: "clima1/" + key, climate: false, on: false, observed: false,
      manual: false, manual_cmd: null, manual_remaining_s: null, owner: "base", cause: "", since_s: 2, ...extra});
    data.state.outputs = [salida("rele"), salida("gas"), salida("clima", {climate: true}),
      salida("agua", {manual: true, manual_cmd: {on: false}, manual_remaining_s: 120}),
      salida("zona", {manual: true, manual_cmd: {on: false}, manual_remaining_s: 120})];
    data.state.sensors = [{key: "clima1/temp", value: 24, age_s: 2}, {key: "clima1/rh", value: 60, age_s: 2},
      {key: "clima2/temp", value: 24, age_s: 2}, {key: "clima2/rh", value: 60, age_s: 2}];
    data.state.phase = "vege"; data.state.light.state = "on"; data.state.wifi = false;
    data.state.controllers = [{id: "control-diseno", variable: "rh", value: 60, target: 60, why: "in_band", active: true}];
    data.state.storage = {kind: "disk", ok: true, last_error: null};
    data.devices = {devices: [{id: "clima1", kind: "clima", driver: "esphome", host: "192.0.2.1", status: "ok",
      last_seen_age_s: 2, silent: false, rssi_dbm: -50, settings: [], seen: ["sensor/Temp", "sensor/HR", "switch/Relé", "switch/Gas", "climate/Aire", "switch/Agua", "switch/Zona"],
      links: [{entity: "sensor/Temp", key: "clima1/temp", role: ""}, {entity: "sensor/HR", key: "clima1/rh", role: ""},
        {entity: "switch/Relé", key: "clima1/rele", role: "deshumidificador"}, {entity: "switch/Gas", key: "clima1/gas", role: "co2_valvula"},
        {entity: "climate/Aire", key: "clima1/clima", role: "aire"}, {entity: "switch/Agua", key: "clima1/agua", role: "bomba"},
        {entity: "switch/Zona", key: "clima1/zona", role: "zona1"}]},
      {id: "clima2", kind: "clima", driver: "esphome", host: "192.0.2.2", status: "new",
        last_seen_age_s: null, settings: [], seen: ["sensor/Temp"], links: []}], retained: []};
    data.virtuals = {virtuals: [{id: "promedio-diseno", op: "average", points: ["clima1", "clima2"]}]};
    data.controllers = {controllers: [{id: "control-diseno", name: "", variable: "rh", enabled: true,
      source: {op: "average", points: ["clima1", "clima2"]}, targets: [], band: 5,
      outputs: [{role: "deshumidificador", direction: "lowers"}], pulse_s: 5, wait_s: 120}]};
    data.phases = {active: "vege", scheduled: null, phases: [{name: "vege", lights_on: "06:00", light_minutes: 1080, day: {temp: 24, rh: 60}, night: {temp: 20, rh: 60}},
      {name: "sin-luz", lights_on: "12:00", light_minutes: 0, day: {temp: 24, rh: 60}, night: {temp: 20, rh: 60}},
      {name: "continua", lights_on: "07:00", light_minutes: 1440, day: {temp: 24, rh: 60}, night: {temp: 20, rh: 60}}]};
    data.rules = {rules: [{id: "regla-diseno", name: "Prueba de diseño", enabled: true, when: {kind: "time", at: "12:00"}, if: [], do: [{kind: "switch", output: "clima1/rele", on: true, minutes: 5}]}]};
    Object.assign(data.settings, {mqtt: {supported: true, connected: false, devices_seen: 0}, mqtt_host: "", mqtt_port: 1883,
      mqtt_user: "", mqtt_password: "", mqtt_base_topic: "zigbee2mqtt", web_password_enabled: false, web_password: "",
      telegram_token: "", telegram_chat: ""});
    data.telegram = {configured: false, pending: false, last: null, test: null};
    data["irrigation/programs"] = {zones: []};
    const f0 = window.fetch, borradores = {...drafts}, manuales = new Map(manualHistory), llamadas = [];
    const json = (body, status = 200) => new Response(JSON.stringify(body), {status, headers: {"Content-Type": "application/json"}});
    const fixture = {data, llamadas, json, interceptar: null, leer: null};
    window.fetch = async (u, opt) => {
      const path = String(u).split("/cp/api/")[1];
      if (!path) return f0(u, opt);
      if (opt?.method === "POST") {
        const body = JSON.parse(opt.body); llamadas.push({path, body});
        if (fixture.interceptar) { const r = await fixture.interceptar(path, body); if (r) return r; }
        if (path === "manual") {
          const o = data.state.outputs.find((x) => x.key === body.output);
          Object.assign(o, {manual: true, manual_cmd: {...body}, on: body.on, observed: body.on, owner: "manual",
            manual_remaining_s: body.minutes === 0 ? null : body.minutes * 60});
        } else if (path === "auto") {
          Object.assign(data.state.outputs.find((x) => x.key === body.output), {manual: false, manual_cmd: null, manual_remaining_s: null});
        } else if (path === "telegram/test") {
          data.telegram = {configured: true, pending: false, last: null, test: {ok: true, status: 200, age_s: 0, detail: ""}};
        } else if (path === "settings") Object.assign(data.settings, body);
        else if (path === "room") Object.assign(data.room, body);
        else if (["controllers", "rules", "phases", "virtuals"].includes(path)) Object.assign(data[path], body);
        return json({ok: true});
      }
      if (fixture.leer) { const r = await fixture.leer(path); if (r) return r; }
      return Object.hasOwn(data, path) ? json(data[path]) : f0(u, opt);
    };
    try { await fn(fixture); } finally {
      window.fetch = f0; clearInterval(timer); timer = null; pendiente = null;
      for (const k of Object.keys(drafts)) delete drafts[k]; Object.assign(drafts, borradores);
      manualHistory.clear(); for (const [k, v] of manuales) manualHistory.set(k, v);
      $$(".toast").forEach((t) => t.remove());
    }
  };
  const salidaDeEquipo = (key) => $$("#app .salida-equipo").find((e) => e.dataset.outputKey === key);
  const selectorDe = (row, modo) => $("button[data-modo=" + modo + "]", row);
  const abrirDuracion = (row) => { const d = $("details.campos-manual", row); if (d) d.open = true; };
  // Pantalla Riego.
  // El device "riego" (bomba + zona1 + zona2) y su "Zona max abierta" van en el fixture; el resto de la sala sale de conDiseno.
  const zonaMax = (valor) => ({kind: "number", name: "Zona max abierta", entity: "zona_max_abierta", value: valor, min: 0, max: 600, step: 1});
  const conRiego = (fn) => conDiseno(async (fx) => {
    const salidaRiego = (key) => ({key, climate: false, on: false, observed: false, manual: false, manual_cmd: null,
      manual_remaining_s: null, owner: "base", cause: "", since_s: 2});
    fx.data.state.outputs = ["riego/bomba", "riego/zona1", "riego/zona2"].map(salidaRiego);
    fx.data.devices = {devices: [{id: "riego", kind: "riego", driver: "esphome", host: "192.0.2.3", status: "ok",
      last_seen_age_s: 2, rssi_dbm: -50, settings: [zonaMax(30)], seen: ["switch/Bomba", "switch/Zona 1", "switch/Zona 2"],
      links: [{entity: "switch/Bomba", key: "riego/bomba", role: "bomba"}, {entity: "switch/Zona 1", key: "riego/zona1", role: "zona1"},
        {entity: "switch/Zona 2", key: "riego/zona2", role: "zona2"}]}], retained: []};
    fx.data.rules = {rules: []};
    return fn(fx);
  });

// Helpers usados por más de un tema (movidos desde los NN al refactor por tema).


  const salidaDiseno = (key, extra = {}) => ({key, climate: false, on: false, observed: false, owner: "", manual: false, manual_remaining_s: null, ...extra});

  const conSalidasDiseno = async (outputs, links, fn) => {
    const pantallaAntes = (await get("views")).pantalla || {};
    const f0 = window.fetch, ordenes = [];
    window.fetch = (u, opts = {}) => {
      const path = String(u).split("/cp/api/")[1];
      if (opts.method === "POST" && /^(manual(?:\/extend)?|auto|irrigate(?:\/.*)?)$/.test(path || "")) {
        ordenes.push({path, body: JSON.parse(opts.body)});
        return Promise.resolve(new Response('{"ok":true}'));
      }
      return f0(u, opts);
    };
    try {
      await conEstado((fx) => { fx.outputs = outputs; fx.controllers = []; fx.irrigation.running = false; }, async (fx) => {
        fx.outputs = outputs; await fn(fx, ordenes);
      }, "estado", {devices: {devices: [{id: "diseno", status: "online", links}]}, controllers: {controllers: []}});
    } finally {
      await enviarPreferencias();
      window.fetch = f0;
      await post("views", {pantalla: pantallaAntes});
    }
  };

  const marcar = (raiz, punto, on) => {
    const cb = $$("label.chk", raiz).find((l) => l.dataset.punto === punto).querySelector("input");
    assert(cb, "no hay casilla de " + punto);
    cb.checked = on; cb.dispatchEvent(new Event("change"));
  };

  const controlCo2 = CTRL("gas", "co2", {band: 100, targets: [{phase: "vege", day: 1000, night: 450}, {phase: "flora", day: 1200}], outputs: [{role: "co2_valvula", direction: "raises"}]});

  const apiCo2 = {
    phases: () => ({active: "vege", phases: FASES}), controllers: () => ({controllers: [controlCo2]}),
    state: (st) => ({...st, phase: "vege", light: {...st.light, state: "on"}, sensors: [...st.sensors, {key: "clima/co2", value: 850, age_s: 2}], controllers: [co2Vivo()]})
  };

  const ys = (panelEl, clase, atributo) => $$("." + clase, panelEl).map((e) => Number(e.getAttribute(atributo)));

  // Un equipo con el escalonado de lámparas del nodo de potencia S3 (un switch config y su espera), como lo lista el master.
  const conLamparas = async (fn, extra = []) => {
    const real = (await get("devices")).devices.find((d) => d.id === "potencia");
    const ajuste = (entity, name, value, k = {}) => ({entity, name, value, unit: null, min: null, max: null, step: null, config: true, kind: "number", ...k});
    const lamparas = {...real, id: "lamparas1", kind: "lamparas", room: "Sala", host: "127.0.0.99", links: [{entity: "switch/Lámparas", key: "lamparas1/lamparas", role: "luz"}],
      seen: ["switch/Luces", "switch/Lámparas", "switch/Escalonar lámparas", "switch/Valvula CO2", "number/Espera entre lámparas"],
      settings: [ajuste("switch/Escalonar lámparas", "Escalonar lámparas", 1, {kind: "switch"}),
        ajuste("number/Espera entre lámparas", "Espera entre lámparas", 2, {unit: "s", min: 0.5, max: 30, step: 0.5}), ...extra]};
    const enviados = [];
    await conHistoria(() => completa({hours: 24, to: 0}), async () => {
      const f1 = window.fetch;
      window.fetch = (u, o) => String(u).endsWith("/cp/api/devices/setting") && o && o.method === "POST"
        ? (enviados.push(JSON.parse(o.body)), Promise.resolve(new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}}))) : f1(u, o);
      try { await fn(tarjeta("lamparas1"), enviados); } finally { window.fetch = f1; }
    }, "dispositivos", {devices: () => ({devices: [real, lamparas]})});
  };

  // Botón de configuración (kind button, entity_category config): un press, no un valor; no entra en Guardar.
  const botonAjuste = (av, nombre) => $$("button", av).find((b) => b.textContent === nombre);

  const abrirInspectorA2 = () => {
    const inspector = $("[data-history-inspector]");
    if (inspector) inspector.open = true;
    return inspector;
  };
