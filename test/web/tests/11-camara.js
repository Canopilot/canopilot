// Cámara: fotos y vistas de cámara.

  // Cámaras (pantalla camara): lista, última foto y frames por fixture. Sin leer, el pedido sigue al master real.
  const conCamaras = (lista, fn) => conDiseno(async (fx) => { fx.data.cameras = lista; await fn(fx); });

  const camDatos = (id, extra = {}) => ({id, name: id === "cam1" ? "Sala" : "Carpa", host: "10.0.0.5", port: 8080,
    photos_per_day: 6, live_interval_s: 1, last_photo: {date: "2026-10-15", file: "120000-000.jpg"}, ...extra});

  const jpegCam = () => new Response(new Uint8Array([0xff, 0xd8, 0xff, 0xd9]), {headers: {"Content-Type": "image/jpeg"}});

  const sinConexion = () => new Response(JSON.stringify({ok: false, error: "sin conexión"}), {status: 503, headers: {"Content-Type": "application/json"}});

  const tarjetaCam = (id) => $(`[data-camara-id="${id}"]`);

  await test("cámara: la última foto guardada aparece primero, con su fecha, antes del primer frame", () => conCamaras([camDatos("cam1")], async (fx) => {
    const pidio = [];
    fx.leer = async (path) => {
      if (!path.endsWith("/frame")) return null;
      pidio.push($('[data-camara-id="cam1"] img.camara-foto')?.getAttribute("src") || null);
      return sinConexion();
    };
    await abrir("camara");
    const card = await until(() => tarjetaCam("cam1"), "tarjeta de la cámara");
    assert($("img.camara-foto", card).getAttribute("src") === "/cp/api/cameras/cam1/photos/2026-10-15/120000-000.jpg", "no muestra primero la última foto");
    assert(/2026-10-15/.test($(".camara-fecha", card)?.textContent || ""), "falta la fecha de la foto");
    await until(() => pidio.length > 0, "primer frame");
    assert(pidio[0]?.endsWith("/2026-10-15/120000-000.jpg"), "el frame salió antes que la foto guardada");
  }));

  await test("cámara: frame uno por vez; el siguiente recién cuando llega el anterior", () => conCamaras([camDatos("cam1")], async (fx) => {
    let enVuelo = 0, maximo = 0, pedidos = 0;
    fx.leer = async (path) => {
      if (!path.endsWith("/frame")) return null;
      pedidos++; enVuelo++; maximo = Math.max(maximo, enVuelo);
      await sleep(600);
      enVuelo--;
      return jpegCam();
    };
    await abrir("camara");
    const card = await until(() => tarjetaCam("cam1"), "tarjeta de la cámara");
    await until(() => pedidos >= 3, "tres frames", 8000);
    assert(maximo === 1, `pidió ${maximo} frames a la vez`);
    assert($("img.camara-foto", card).getAttribute("src").startsWith("blob:"), "el frame no llegó a la pantalla");
  }));

  await test("cámara: 503 pone el chip Sin conexión, conserva la última foto y reintenta cada 10 s sin bucle", () => conCamaras([camDatos("cam1")], async (fx) => {
    let pedidos = 0;
    fx.leer = async (path) => {
      if (!path.endsWith("/frame")) return null;
      pedidos++;
      return sinConexion();
    };
    await abrir("camara");
    await until(() => $(".camara-estado", tarjetaCam("cam1"))?.textContent === "Sin conexión" && $(".camara-estado", tarjetaCam("cam1")).classList.contains("bad"), "chip de sin conexión");
    await sleep(1500);
    assert(pedidos === 1, `pidió ${pedidos} frames con la cámara caída; debía esperar`);
    assert($("img.camara-foto", tarjetaCam("cam1")).getAttribute("src").endsWith("/120000-000.jpg"), "perdió la última foto");
    await until(() => pedidos >= 2, "reintento a los 10 s", 11000);
  }));

  await test("cámara: pestaña oculta corta los frames y al volver retoma", () => conCamaras([camDatos("cam1")], async (fx) => {
    let pedidos = 0, oculta = false;
    fx.leer = async (path) => {
      if (!path.endsWith("/frame")) return null;
      pedidos++;
      return jpegCam();
    };
    Object.defineProperty(document, "hidden", {configurable: true, get: () => oculta});
    try {
      await abrir("camara");
      await until(() => pedidos >= 2, "frames iniciales", 6000);
      oculta = true; document.dispatchEvent(new Event("visibilitychange"));
      await sleep(400);
      const antes = pedidos;
      await sleep(2500);
      assert(pedidos === antes, `siguió pidiendo frames con la pestaña oculta (${pedidos - antes})`);
      oculta = false; document.dispatchEvent(new Event("visibilitychange"));
      await until(() => pedidos > antes, "retoma al volver", 6000);
    } finally { delete document.hidden; }
  }));

  await test("cámara: dos cámaras, cada una con su última foto y su propio frame", () => conCamaras([camDatos("cam1"), camDatos("cam2", {last_photo: {date: "2026-10-14", file: "091500-200.jpg"}})], async (fx) => {
    const frames = {cam1: 0, cam2: 0};
    let soltar;
    const puerta = new Promise((r) => { soltar = r; });
    fx.leer = async (path) => {
      const m = path.match(/^cameras\/(\w+)\/frame$/);
      if (!m) return null;
      await puerta; // el frame en vivo reemplaza la foto del visor; se suelta recién después de mirar las fotos guardadas
      frames[m[1]]++;
      return jpegCam();
    };
    await abrir("camara");
    const t1 = await until(() => tarjetaCam("cam1"), "tarjeta de cam1");
    const t2 = await until(() => tarjetaCam("cam2"), "tarjeta de cam2");
    assert($("img.camara-foto", t1).getAttribute("src").endsWith("/2026-10-15/120000-000.jpg"), "cam1 no muestra su foto");
    assert($("img.camara-foto", t2).getAttribute("src").endsWith("/2026-10-14/091500-200.jpg"), "cam2 no muestra su foto");
    soltar();
    await until(() => frames.cam1 > 0 && frames.cam2 > 0, "frames de ambas cámaras", 6000);
  }));

  await test("cámara: Sacar foto pide la captura y muestra la foto nueva", () => conCamaras([camDatos("cam1", {live_interval_s: 60})], async (fx) => {
    fx.leer = async (path) => (path.endsWith("/frame") ? sinConexion() : null);
    fx.interceptar = async (path) => (path === "cameras/cam1/photo" ? fx.json({ok: true, date: "2026-10-16", file: "130000-000.jpg"}) : null);
    await abrir("camara");
    const card = await until(() => tarjetaCam("cam1"), "tarjeta de la cámara");
    $$("button", card).find((b) => b.textContent === "Sacar foto").click();
    await until(() => $("img.camara-foto", card).getAttribute("src").endsWith("/2026-10-16/130000-000.jpg"), "foto nueva");
    assert(fx.llamadas.some((l) => l.path === "cameras/cam1/photo"), "no pidió la captura");
  }));

  await test("cámara: la galería pide el día elegido y guardar la config manda la lista sin última foto", () => conCamaras([camDatos("cam1")], async (fx) => {
    fx.leer = async (path) => {
      if (path.endsWith("/frame")) return sinConexion();
      if (path === "cameras/cam1/photos?date=2026-10-14") return fx.json({dates: ["2026-10-15", "2026-10-14"], date: "2026-10-14", files: ["091500-200.jpg"]});
      if (path === "cameras/cam1/photos") return fx.json({dates: ["2026-10-15", "2026-10-14"], date: "2026-10-15", files: ["120000-000.jpg"]});
      return null;
    };
    await abrir("camara");
    const card = await until(() => tarjetaCam("cam1"), "tarjeta de la cámara");
    const dia = await until(() => $(".camara-dia", card), "selector de día");
    dia.value = "2026-10-14";
    dia.dispatchEvent(new Event("change"));
    await until(() => $('[data-camara-foto="091500-200.jpg"]', card), "foto del día pedido");
    const nombre = $('.camara-config input[name="name"]', card);
    assert(nombre, "falta el campo nombre de la config");
    nombre.value = "Sala nueva";
    $(".camara-config .camara-guardar", card).click();
    const envio = await until(() => fx.llamadas.find((l) => l.path === "cameras"), "POST de la lista");
    assert(Array.isArray(envio.body) && envio.body[0].name === "Sala nueva" && !("last_photo" in envio.body[0]), "la lista no va sin last_photo");
  }));

  await test("cámara: agregar manda la lista con la nueva, con id libre, defaults y sin última foto", () => conCamaras([camDatos("cam1")], async (fx) => {
    fx.leer = async (path) => (path.endsWith("/frame") ? sinConexion() : null);
    await abrir("camara");
    await until(() => tarjetaCam("cam1"), "tarjeta de la cámara");
    const alta = await until(() => $(".camara-alta"), "formulario de alta");
    $('[name="name"]', alta).value = "Patio";
    $('[name="host"]', alta).value = "192.168.1.50";
    $(".camara-agregar", alta).click();
    const envio = await until(() => fx.llamadas.find((l) => l.path === "cameras"), "POST de la lista");
    const nueva = envio.body[1];
    assert(envio.body.length === 2 && envio.body[0].id === "cam1", "la lista no conserva la cámara existente");
    assert(nueva.id === "cam2" && nueva.name === "Patio" && nueva.host === "192.168.1.50", "la cámara nueva no tiene id o datos");
    assert(nueva.port === 8080 && nueva.photos_per_day === 4 && nueva.live_interval_s === 1, "faltan los defaults de camera.h");
    assert(!("last_photo" in nueva) && !("last_photo" in envio.body[0]), "la lista no va sin last_photo");
  }));

  // Una cámara quitada deja sus fotos en disco: el alta no toma ese id aunque no esté en la lista.
  await test("cámara: el alta saltea los ids con carpeta de fotos de una cámara quitada", () => conCamaras([camDatos("cam1")], async (fx) => {
    fx.leer = async (path) => {
      if (path.endsWith("/frame")) return sinConexion();
      if (path === "cameras/photo-ids") return fx.json(["cam2"]);
      return null;
    };
    await abrir("camara");
    await until(() => tarjetaCam("cam1"), "tarjeta de la cámara");
    const alta = await until(() => $(".camara-alta"), "formulario de alta");
    $('[name="name"]', alta).value = "Patio";
    $('[name="host"]', alta).value = "192.168.1.50";
    $(".camara-agregar", alta).click();
    const envio = await until(() => fx.llamadas.find((l) => l.path === "cameras"), "POST de la lista");
    assert(envio.body[1].id === "cam3", `la cámara nueva tomó ${envio.body[1].id}; cam2 tiene fotos de otra cámara y debía saltearse`);
  }));

  await test("cámara: guardar una no pisa lo que otra pantalla cambió o agregó después de abrir", () => conCamaras([camDatos("cam1"), camDatos("cam2")], async (fx) => {
    fx.leer = async (path) => (path.endsWith("/frame") ? sinConexion() : null);
    await abrir("camara");
    const card = await until(() => tarjetaCam("cam1"), "tarjeta de la cámara");
    fx.data.cameras = [camDatos("cam1"), camDatos("cam2", {photos_per_day: 12}), camDatos("cam3", {name: "Secado"})];
    $('.camara-config input[name="name"]', card).value = "Sala nueva";
    $(".camara-config .camara-guardar", card).click();
    const envio = await until(() => fx.llamadas.find((l) => l.path === "cameras"), "POST de la lista");
    assert(envio.body.map((c) => c.id + ":" + c.name + ":" + c.photos_per_day).join() === "cam1:Sala nueva:6,cam2:Carpa:12,cam3:Secado:6",
      "mandó la lista de cuando se abrió: " + JSON.stringify(envio.body));
  }));

  await test("cámara: quitar pide confirmación y manda la lista sin esa cámara", () => conCamaras([camDatos("cam1"), camDatos("cam2")], async (fx) => {
    fx.leer = async (path) => (path.endsWith("/frame") ? sinConexion() : null);
    await abrir("camara");
    const card = await until(() => tarjetaCam("cam1"), "tarjeta de la cámara");
    const quitar = await until(() => $(".danger", card), "botón Quitar");
    quitar.click();
    assert(!fx.llamadas.some((l) => l.path === "cameras"), "el primer toque ya quitó la cámara");
    quitar.click();
    const envio = await until(() => fx.llamadas.find((l) => l.path === "cameras"), "POST de la lista");
    assert(envio.body.length === 1 && envio.body[0].id === "cam2", "la lista no quedó sin cam1");
    assert(!("last_photo" in envio.body[0]), "la lista no va sin last_photo");
  }));

  await test("cámara: orden de la tarjeta: nombre y chip de estado arriba, visor a todo el ancho, fecha, Sacar foto, galería, Configurar con Quitar adentro", () => conCamaras([camDatos("cam1")], async (fx) => {
    fx.leer = async (path) => (path.endsWith("/frame") ? sinConexion() : null);
    await abrir("camara");
    const card = await until(() => tarjetaCam("cam1"), "tarjeta de la cámara");
    const visor = $(".camara-visor", card), nombre = $("h2.camara-nombre", card), fecha = $(".camara-fecha", card), estado = $(".camara-estado", card);
    const sacar = $$("button", card).find((b) => b.textContent === "Sacar foto"), galeria = $(".camara-galeria", card);
    const config = $("details.camara-config", card), quitar = $(".danger", card), guardar = $(".camara-guardar", card);
    const antes = (a, b) => !!(a.compareDocumentPosition(b) & Node.DOCUMENT_POSITION_FOLLOWING);
    assert(visor.getBoundingClientRect().width >= card.getBoundingClientRect().width * 0.8, "el visor no ocupa el ancho de la tarjeta");
    assert(antes(nombre, estado) && antes(estado, visor) && antes(visor, fecha), "el nombre, el estado, el visor y la fecha no van en ese orden");
    assert(nombre.closest(".card-head") && nombre.closest(".card-head") === estado.closest(".card-head") && estado.classList.contains("chip"),
      "el nombre y el chip de estado no van juntos en la cabecera");
    assert(sacar && sacar.className === "" && antes(fecha, sacar) && antes(sacar, galeria), "Sacar foto no va sin clase entre la fecha y la galería");
    assert(antes(galeria, config) && config.contains(quitar) && antes(guardar, quitar), "Quitar no va al final de Configurar");
  }));

  await test("cámara: la galería tiene el selector de día con etiqueta Día y miniaturas en grilla de 96 px mínimo y 4:3", () => conCamaras([camDatos("cam1")], async (fx) => {
    const fotos = ["091500-200.jpg", "093000-000.jpg", "100000-000.jpg"];
    fx.leer = async (path) => {
      if (path.endsWith("/frame")) return sinConexion();
      if (path === "cameras/cam1/photos") return fx.json({dates: ["2026-10-15"], date: "2026-10-15", files: fotos});
      return null;
    };
    await abrir("camara");
    const card = await until(() => tarjetaCam("cam1"), "tarjeta de la cámara");
    const dia = await until(() => $(".camara-dia", card), "selector de día");
    assert(campo(card, "Día") === dia, "el selector de día no tiene la etiqueta Día");
    const grilla = await until(() => $(".camara-fotos", card), "grilla de miniaturas");
    await until(() => $$("[data-camara-foto]", card).length === 3, "tres miniaturas");
    assert(getComputedStyle(grilla).display === "grid", "las miniaturas no van en grilla");
    const [m1, m2] = $$("[data-camara-foto]", card), r1 = m1.getBoundingClientRect(), r2 = m2.getBoundingClientRect();
    assert(r1.width >= 95 && Math.abs(r1.top - r2.top) < 2 && r2.left > r1.left, "las miniaturas no quedan de a varias por fila con al menos 96 px");
    const ir = $("img", m1).getBoundingClientRect();
    assert(Math.abs(ir.width - r1.width) < 2 && Math.abs(ir.height / ir.width - 0.75) < 0.02, "la imagen no ocupa la miniatura en 4:3");
  }));

  await test("cámara: en la alta, una URL pegada manda host y puerto separados; sin puerto, 8080", () => conCamaras([camDatos("cam1")], async (fx) => {
    fx.leer = async (path) => (path.endsWith("/frame") ? sinConexion() : null);
    await abrir("camara");
    await until(() => tarjetaCam("cam1"), "tarjeta de la cámara");
    const casos = [["http://192.168.1.50:8081/snapshot", "192.168.1.50", 8081], ["https://cam.local/foto.jpg", "cam.local", 8080], ["10.0.0.7:9000", "10.0.0.7", 9000]];
    const postsCam = () => fx.llamadas.filter((l) => l.path === "cameras");
    for (const [entrada, host, port] of casos) {
      const alta = $(".camara-alta"), antes = postsCam().length;
      $('[name="name"]', alta).value = "Patio";
      $('[name="host"]', alta).value = entrada;
      $(".camara-agregar", alta).click();
      const envio = await until(() => (postsCam().length > antes ? postsCam().at(-1) : null), "POST con " + entrada);
      const nueva = envio.body[1];
      assert(nueva.host === host && nueva.port === port, `"${entrada}" mandó host ${nueva.host} y puerto ${nueva.port}`);
      await until(() => $(".camara-alta") !== alta, "formulario recargado");
    }
  }));

  await test("cámara: en la alta, un puerto que no es número no se manda y se dice", () => conCamaras([camDatos("cam1")], async (fx) => {
    fx.leer = async (path) => (path.endsWith("/frame") ? sinConexion() : null);
    await abrir("camara");
    await until(() => tarjetaCam("cam1"), "tarjeta de la cámara");
    const alta = $(".camara-alta");
    $('[name="name"]', alta).value = "Patio";
    $('[name="host"]', alta).value = "10.0.0.7:abc";
    $(".camara-agregar", alta).click();
    const msg = await until(() => $(".camara-alta-msg")?.textContent, "mensaje del puerto");
    assert(msg.includes("puerto"), "no dice nada del puerto: " + msg);
    assert(!fx.llamadas.some((l) => l.path === "cameras"), "mandó la lista con un puerto inválido");
  }));

  await test("cámara: el visor y la foto usan var(--bg) del tema, no negro fijo", () => conCamaras([camDatos("cam1")], async (fx) => {
    fx.leer = async (path) => (path.endsWith("/frame") ? sinConexion() : null);
    const tema = document.documentElement.dataset.theme;
    document.documentElement.dataset.theme = "light";
    try {
      await abrir("camara");
      const card = await until(() => tarjetaCam("cam1"), "tarjeta de la cámara");
      const probe = document.createElement("div");
      probe.style.backgroundColor = "var(--bg)";
      document.body.append(probe);
      const esperado = getComputedStyle(probe).backgroundColor;
      probe.remove();
      assert(esperado && esperado !== "rgb(0, 0, 0)", "el tema claro no da un --bg distinto de negro: " + esperado);
      assert(getComputedStyle($(".camara-visor", card)).backgroundColor === esperado, "el visor no usa var(--bg)");
      assert(getComputedStyle($("img.camara-foto", card)).backgroundColor === esperado, "la foto no usa var(--bg)");
    } finally {
      if (tema) document.documentElement.dataset.theme = tema; else delete document.documentElement.dataset.theme;
    }
  }));

  // Respaldo contra el master real, sin mock: la cámara quitada vuelve con sus campos al restaurar el respaldo.
  await test("cámara: ida y vuelta del respaldo devuelve la cámara quitada con sus campos", async () => {
    const campos = (c) => ({id: c.id, name: c.name, host: c.host, port: c.port, photos_per_day: c.photos_per_day, live_interval_s: c.live_interval_s});
    const semilla = [
      {id: "cam1", name: "Sala", host: "10.0.0.5", port: 8080, photos_per_day: 6, live_interval_s: 1},
      {id: "cam2", name: "Carpa", host: "10.0.0.6", port: 8080, photos_per_day: 6, live_interval_s: 1},
    ];
    const antes = await get("cameras");
    try {
      await post("cameras", semilla);
      const respaldo = await get("backup");
      const lista = await get("cameras");
      assert(lista.length === 2, "la semilla no quedó guardada");
      const primera = lista[0];
      await post("cameras", lista.slice(1));
      assert(!(await get("cameras")).some((c) => c.id === primera.id), "la cámara no se quitó");
      const r = await fetch("/cp/api/backup", {method: "POST", headers: {"Content-Type": "application/json"}, body: JSON.stringify(respaldo)});
      assert(r.status === 200, `el respaldo se restauró con ${r.status}`);
      const vuelta = (await get("cameras")).find((c) => c.id === primera.id);
      assert(vuelta, "el respaldo no devolvió la cámara quitada");
      assert(JSON.stringify(campos(vuelta)) === JSON.stringify(campos(primera)), "la cámara volvió con otros campos");
    } finally {
      await post("cameras", antes.map(campos));
    }
  });

  await test("cámara: sin día elegido la galería agrupa los 3 días más recientes con su rótulo y cantidad; la fecha dice hace cuánto", () => conCamaras([camDatos("cam1")], async (fx) => {
    const dias = ["2026-10-12", "2026-10-13", "2026-10-14", "2026-10-15"];
    fx.leer = async (path) => {
      if (path.endsWith("/frame")) return sinConexion();
      if (path === "cameras/cam1/photos") return fx.json({dates: dias, date: "2026-10-15", files: ["120000-000.jpg", "130000-000.jpg"]});
      const m = /^cameras\/cam1\/photos\?date=(.+)$/.exec(path);
      return m ? fx.json({dates: dias, date: m[1], files: ["091500-200.jpg"]}) : null;
    };
    await abrir("camara");
    const card = await until(() => tarjetaCam("cam1"), "tarjeta de la cámara");
    const grupos = await until(() => { const g = $$(".camara-grupo h3", card).map((x) => x.textContent); return g.length ? g : null; }, "grupos de la galería");
    assert(grupos.length === 3 && /^(Hoy|15\/10) · 2 fotos$/.test(grupos[0]) && /^(Ayer|14\/10) · 1 foto$/.test(grupos[1]) && /^13\/10 · 1 foto$/.test(grupos[2]), "grupos: " + grupos);
    assert($(".camara-dia", card).value === "" && /Últimos 3 días/.test($(".camara-dia", card).textContent), "el selector no arranca en los últimos 3 días");
    await until(() => / · hace \d+ días · \d+ fotos por día$/.test($(".camara-fecha", card).textContent), "la antigüedad de la última foto: " + $(".camara-fecha", card).textContent);
  }));

  await test("cámara: sin cámaras lo explica y deja el alta abierta", () => conCamaras([], async () => {
    await abrir("camara");
    const alta = await until(() => $(".camara-alta"), "formulario de alta");
    assert(alta.tagName === "SECTION" && visible($("input", alta)), "el formulario entra plegado sin cámaras");
    assert($$("#app .card").length === 1 && /horas de luz/i.test(alta.textContent), "hay tarjetas duplicadas o falta el horario");
  }));

  await test("los cuadros en vivo no borran un error de Sacar foto", () => conCamaras([camDatos("cam1")], async (fx) => {
    let frames = 0, capturas = 0;
    fx.leer = async (ruta) => {
      if (!ruta.endsWith("/frame")) return null;
      frames++;
      return jpegCam();
    };
    fx.interceptar = async (ruta) => {
      if (ruta !== "cameras/cam1/photo") return null;
      return ++capturas === 1 ? sinConexion() : fx.json({ok: true, date: "2026-10-16", file: "130000-000.jpg"});
    };
    await abrir("camara");
    const card = await until(() => tarjetaCam("cam1"), "la cámara");
    const sacar = boton(card, "Sacar foto");
    sacar.click();
    const error = await until(() => {
      const aviso = $(".camara-captura", card)?.textContent;
      return aviso?.includes("No se pudo sacar la foto") && aviso;
    }, "el error junto al botón");
    const anteriores = frames;
    await until(() => frames >= anteriores + 2, "nuevos frames después del error");
    assert($(".camara-captura", card).textContent === error && $(".camara-estado", card).textContent === "En vivo", "el frame borró el error de captura");
    sacar.click();
    await until(() => $(".camara-captura", card).textContent === "Foto guardada.", "la próxima captura reemplaza el resultado");
  }));

  await test("cámara: el master ESP32 (cameras:false) no la ofrece en el menú; el de PC sí", () => conDiseno(async (fx) => {
    await abrir("estado");
    await until(() => $('#nav a[href="#camara"]'), "entrada Cámara con el master de PC");
    fx.data.state.cameras = false;
    await abrir("riego");
    await until(() => $("#nav a[href='#riego']") && !$('#nav a[href="#camara"]'), "el menú sin Cámara con el master ESP32");
  }));

  await test("cámara alta verificada: prueba el snapshot, informa formato y timeout y conserva el formulario para reintentar", () => conCamaras([], async (fx) => {
    let responder;
    fx.interceptar = (path) => path === "cameras/probe"
      ? new Promise((resolve) => { responder = (status) => resolve(fx.json({ok: status === 200}, status)); })
      : null;
    await abrir("camara");
    const alta = await until(() => $(".camara-alta"), "formulario de alta");
    const nombre = $('[name="name"]', alta), host = $('[name="host"]', alta);
    const agregar = $(".camara-agregar", alta), aviso = $(".camara-alta-msg", alta);
    nombre.value = "Patio";
    host.value = "cam.local:8081";
    host.focus();
    const scroll = window.scrollY;
    agregar.click();
    await until(() => responder, "pedido de prueba al master");
    assert(agregar.getAttribute("aria-disabled") === "true" && aviso.textContent.includes("Probando"), "falta el estado de la prueba en curso");
    assert(fx.llamadas.length === 1 && fx.llamadas[0].body.host === "cam.local" && fx.llamadas[0].body.port === 8081, "no probó el endpoint ingresado");
    responder(422);
    await until(() => agregar.getAttribute("aria-disabled") === "false" && /no devuelve JPEG/i.test(aviso.textContent), "resultado de formato");
    assert(document.activeElement === host && window.scrollY === scroll && $(".camara-alta") === alta, "perdió foco, scroll o formulario");
    assert(nombre.value === "Patio" && host.value === "cam.local:8081", "perdió el borrador");
    responder = null; agregar.click();
    await until(() => responder, "segundo pedido de prueba");
    responder(504);
    await until(() => agregar.getAttribute("aria-disabled") === "false" && /no respondió a tiempo/i.test(aviso.textContent), "resultado de timeout");
    assert(!fx.llamadas.some(({path}) => path === "cameras"), "guardó una cámara sin JPEG");
    responder = null; agregar.click();
    await until(() => responder, "tercer pedido de prueba");
    responder(200);
    const guardado = await until(() => fx.llamadas.find(({path}) => path === "cameras"), "guardado tras recibir JPEG");
    assert(guardado.body.length === 1 && guardado.body[0].name === "Patio", "el reintento no agregó una sola cámara");
  }));

  await test("cámara alta verificada: un enlace directo en ESP32 explica la capacidad sin consultar cámaras", () => conDiseno(async (fx) => {
    fx.data.state.cameras = false;
    const pedidos = [];
    fx.leer = (path) => {
      if (path.startsWith("cameras")) { pedidos.push(path); return fx.json([]); }
      return null;
    };
    await abrir("estado");
    await until(() => !$('#nav a[href="#camara"]'), "capacidad actualizada");
    await abrir("camara");
    await until(() => $("#app").textContent.includes("master de PC"), "explicación en Cámara");
    assert(!$(".camara-alta") && pedidos.length === 0, "una pantalla sin soporte consultó cámaras o mostró el alta");
  }));
