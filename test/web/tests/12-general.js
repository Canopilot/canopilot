// General: pruebas transversales a varias pantallas (diseño, pulido, errores de API).

  for (const p of PANTALLAS) {
    await test("pantalla " + p + ": carga, sin scroll horizontal y sin null/undefined/NaN sueltos", async () => {
      await abrir(p);
      assert(document.documentElement.scrollWidth <= innerWidth, "scrollWidth " + document.documentElement.scrollWidth + " > " + innerWidth);
      const suelto = /(^|[\s>])(null|undefined|NaN)($|[\s<])/.exec($("#app").innerText);
      assert(!suelto, "texto suelto en la pantalla: " + (suelto && suelto[2]));
      // En Estado, una sola hora: si la barra de la fase la marca, la de arriba se esconde (salvo la estimada, con ≈).
      const barraConHora = !!$(".cycle-now-label") && !$("#hora").classList.contains("estimada");
      assert($("#hora").hidden === (p !== "estado" || barraConHora), p + ": la hora se muestra fuera de Estado o repetida");
      assert(!$("#tema"), "quedó el botón de tema en la cabecera");
      // La casilla nativa queda sólo para elegir varios de una lista (clase casilla); todo lo demás es switch.
      for (const checkbox of $$("#app input[type=checkbox]:not(.casilla)"))
        assert(checkbox.getAttribute("role") === "switch" && getComputedStyle(checkbox).appearance === "none", p + ": quedó una casilla nativa");
      for (const s of $$("#app summary"))
        assert(s.classList.contains("con-flecha") && s.querySelectorAll(":scope > .flecha,:scope > .chevron").length === 1, p + ": plegable sin un único chevron");
    });
  }

  // Un salto a una pantalla que el router no conoce cae en Estado sin avisar: se revisan todos en la fuente, no sólo los que se dibujan.
  await test("navegación: todo link o salto interno de la fuente lleva a una pantalla que existe", async () => {
    const fuente = $$("script:not([src])").map((s) => s.textContent).join("\n");
    const destinos = [...new Set([...fuente.matchAll(/(?:href: *|location\.hash *= *)"#([a-z]+)/g)].map((m) => m[1]))];
    assert(destinos.length >= 5, "no se encontraron los saltos internos en la fuente: " + destinos.join(", "));
    const rotos = destinos.filter((d) => d !== "estado" && rutaDe("#" + d) === "estado");
    assert(!rotos.length, "saltos a pantallas que no existen (caen en Estado): " + rotos.map((d) => "#" + d).join(", "));
  });

  await test("carga: las siete pantallas rechazan APIs en 500", async () => {
    const f0 = window.fetch;
    window.fetch = () => Promise.resolve(new Response('{"error":"prueba 500"}', {status: 500}));
    try {
      for (const p of PANTALLAS) {
        let rechazo = false;
        try { await abrir(p); } catch (e) { rechazo = /falló la carga/.test(e.message); }
        assert(rechazo, "pasó en falso " + p);
      }
    } finally { window.fetch = f0; }
  });

  await test("diseño: títulos, botones y opciones empiezan con mayúscula y ninguno va en MAYÚSCULAS sostenidas", async () => {
    for (const p of PANTALLAS) {
      await abrir(p);
      for (const e of $$("#app h2, #app h3, #app summary, #app button:not(.help), #nav a")) {
        if (e.matches(".equipo > summary, .equipo > summary h2")) continue;
        const t = e.textContent.trim();
        if (!t || !visible(e) && !e.closest("nav")) continue;
        assert(t[0] === t[0].toUpperCase() && !/^[a-záéíóúñ]/.test(t), p + ": «" + t.slice(0, 40) + "» empieza en minúscula");
        assert(!/^[A-ZÁÉÍÓÚÑ ]{6,}$/.test(t), p + ": «" + t + "» está en mayúsculas sostenidas");
        assert(getComputedStyle(e).textTransform === "none", p + ": «" + t.slice(0, 30) + "» usa text-transform " + getComputedStyle(e).textTransform);
      }
    }
  });

  await test("orden: bloquea doble toque en vuelo; Deshacer revierte y dura 6 s", async () => {
    await conOrdenes(async (llamadas) => conPanelesManualesParaTest(["riego/zona1"], async (panelDe) => {
      const f0 = window.fetch; let liberar;
      window.fetch = (u, o) => String(u).endsWith("/cp/api/manual") ? new Promise((r) => { liberar = () => r(new Response('{"ok":true}')); llamadas.push({path: "manual", body: JSON.parse(o.body)}); }) : f0(u, o);
      try {
        const b = $$("button", panelDe("riego/zona1")).find((b) => b.dataset.modo === "ON");
        b.click(); b.click();
        assert(b.disabled && llamadas.length === 1, "doble POST o botón habilitado");
        liberar(); window.fetch = f0;
        await until(() => $$(".toast button").some((b) => b.textContent === "Deshacer"), "Deshacer");
        await clic($$(".toast button").find((b) => b.textContent === "Deshacer"));
        assert(llamadas.some((l) => l.path === "auto" && l.body.output === "riego/zona1"), "no revirtió a auto");
        await clic($$("button", panelDe("riego/zona1")).find((b) => b.dataset.modo === "ON"));
        await sleep(2500); assert($$(".toast button").some((b) => b.textContent === "Deshacer"), "aviso duró menos de 6\u00a0s");
        await sleep(3800); assert(!$$(".toast button").some((b) => b.textContent === "Deshacer"), "aviso no venció");
      } finally { window.fetch = f0; }
    }));
  });

  await test("manual: arranca sin plazo; al destildarlo el plazo arranca en 30 y lo escrito es lo que se manda", async () => {
    const binaria = (await get("state")).outputs.find((o) => !o.climate && !o.key.endsWith("/co2") && !o.key.startsWith("riego/"));
    assert(binaria, "el fixture necesita una salida común");
    delete drafts["min:" + binaria.key]; delete drafts["forever:" + binaria.key];  // otro test pudo dejar un borrador
    await conOrdenes(async (llamadas) => conPanelesManualesParaTest([binaria.key], async (panelDe) => {
      const p = panelDe(binaria.key), boton = (m) => $("button[data-modo=" + m + "]", p);
      const mins = $('[data-draft="min:' + binaria.key + '"]', p);
      assert(mins.value === "30", "el plazo no arranca en 30: «" + mins.value + "»");
      const textos = () => ["ON", "OFF", "AUTO"].map((m) => boton(m).textContent).join(" | ");
      // Los botones dicen ON, OFF y AUTO en todos lados; la nota de abajo dice el plazo.
      const nota = () => $(".nota-manual", p).textContent;
      assert(textos() === "ON | OFF | AUTO", "los botones no dicen ON, OFF y AUTO: " + textos());
      const forever = $('[data-draft="forever:' + binaria.key + '"]', p);
      assert(forever.checked && mins.disabled && /sin plazo/.test(nota()), "el manual no arranca sin plazo: " + nota());
      forever.checked = false; forever.dispatchEvent(new Event("change", {bubbles: true}));
      assert(/por 30\u00a0min/.test(nota()) && /detiene el automático/.test(nota()), "la nota no dice el plazo ni que OFF detiene el automático: " + nota());
      mins.value = "45"; mins.dispatchEvent(new Event("input", {bubbles: true}));
      assert(/por 45\u00a0min/.test(nota()), "la nota no sigue al plazo escrito: " + nota());
      await clic(boton("ON"));
      await until(() => llamadas.some((l) => l.path === "manual"), "la orden manual");
      const orden = llamadas.find((l) => l.path === "manual").body;
      assert(orden.minutes === 45 && orden.on === true, "lo mandado no es lo que dice el botón: " + JSON.stringify(orden));
    }));
  });

  await test("manual: una salida de riego no ofrece botones deshabilitados: lleva a Riego", async () => {
    const o = (await get("state")).outputs.find((x) => x.key.startsWith("riego/"));
    assert(o, "el fixture necesita una salida de riego");
    const panel = manualControls({...o, riego: true}, async () => {}, []);
    assert(!$("button", panel), "quedaron botones en una salida de riego");
    assert($("a", panel)?.getAttribute("href") === "#riego", "la salida de riego no lleva a Riego");
  });

  await test("pulido: la barra de luz usa el reloj corto del master y no inventa hora sin reloj", async () => {
    for (const [local, epoch] of [["2026-10-01 05:57", 1790830657], ["2026-10-01 23:59:37", 1790899177]]) {
      await conEstado((s) => { s.time = {valid: true, local, epoch}; }, async () => {
        assert(!$(".metric.light") && $("#hora").textContent === local.slice(11, 16), "la hora tiene que quedar corta y Luces fuera de las métricas");
        assert($(".cycle-now") && $(".cycle-now").textContent === "", "el marcador repite la hora: " + $(".cycle-now")?.textContent);
        const min = Number(local.slice(11, 13)) * 60 + Number(local.slice(14, 16));
        assert(Math.abs(parseFloat($(".cycle-now").style.left) - min / 14.4) < 0.02, "posición del marcador");
      });
    }
    await conEstado((s) => { s.time = {valid: false}; }, async () => {
      assert(!$(".cycle-now") && $("#hora").textContent === "Sin hora", "inventó una hora sin reloj");
    });
  });

  await test("pulido final: lecturas y duraciones unen número y unidad con U+00A0", () => {
    for (const [variable, valor, esperado] of [["temp", 30, "30\u00a0°C"], ["rh", 60, "60\u00a0%"],
      ["vpd", 1.2, "1,2\u00a0kPa"], ["co2", 900, "900\u00a0ppm"], ["lux", 100, "100\u00a0lx"]])
      assert(conUnidad(valor, variable) === esperado, variable + ": " + conUnidad(valor, variable));
    for (const [fn, segundos, esperado] of [[segs, 30, "30\u00a0s"], [segs, 120, "2\u00a0min"], [segs, 3600, "1\u00a0h"],
      [dur, 65, "1\u00a0min 05\u00a0s"], [dur, 3900, "1\u00a0h 05\u00a0min"],
      [graficosApp.utilidades.duracion, 90, "1,5\u00a0min"], [graficosApp.utilidades.horasYMinutos, 3900, "1\u00a0h 5\u00a0min"]])
      assert(fn(segundos) === esperado, fn.name + ": " + fn(segundos));
  });

  await test("POST sin respuesta: error incierto con 'Sin respuesta: no se sabe si se aplicó' y toast", async () => {
    const f0 = window.fetch;
    window.fetch = (u, o) => o && o.method === "POST" ? Promise.reject(new TypeError("Failed to fetch")) : f0(u, o);
    try {
      let err = null;
      await api("irrigation/pump", {pressure_switch: true}).catch((e) => { err = e; });
      assert(err && err.message === "Sin respuesta: no se sabe si se aplicó" && err.uncertain === true, "el POST sin respuesta no dice que no se sabe si se aplicó: " + (err && err.message));
      await save("irrigation/pump", {pressure_switch: true});
      assert(/Sin respuesta: no se sabe si se aplicó/.test($$(".toast").at(-1)?.textContent || ""), "sin toast 'Sin respuesta'");
    } finally { window.fetch = f0; }
  });
