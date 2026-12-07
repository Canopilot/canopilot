// Riego en el lugar, gráficos sin tirar el SVG, guardar sólo lo editado, línea día/noche.
const contrasteUx = (fg, bg) => {
  const canales = (c) => (c.match(/[\d.]+/g) || []).map(Number);
  const lin = (v) => { const x = v / 255; return x <= 0.04045 ? x / 12.92 : ((x + 0.055) / 1.055) ** 2.4; };
  const L = (rgb) => 0.2126 * lin(rgb[0]) + 0.7152 * lin(rgb[1]) + 0.0722 * lin(rgb[2]);
  const sobre = (a, b) => a.slice(0, 3).map((c, i) => c * a[3] + b[i] * (1 - a[3]));
  const A = canales(fg), B = canales(bg);
  if (A.length < 3 || B.length < 3) return 0;
  const fa = A.length > 3 ? A[3] : 1, ba = B.length > 3 ? B[3] : 1;
  const pintado = sobre([...A.slice(0, 3), fa], [...B.slice(0, 3), ba].slice(0, 3).concat(1));
  const hi = Math.max(L(pintado), L(B)), lo = Math.min(L(pintado), L(B));
  return (hi + 0.05) / (lo + 0.05);
};
const colorPintado = (el, prop) => {
  const s = getComputedStyle(el);
  const op = Number(s.opacity);
  const base = s[prop] || "";
  if (!(op < 1)) return base;
  const m = (base.match(/[\d.]+/g) || []).map(Number);
  if (m.length < 3) return base;
  const a = (m[3] ?? 1) * op;
  return `rgba(${m[0]}, ${m[1]}, ${m[2]}, ${a})`;
};

await test("riego hoy: manual primero y el sondeo actualiza chip, cuenta y líneas en el lugar", async () => {
  const ms0 = STATE_MS;
  STATE_MS = 400;
  try {
    await conRiego(async (fx) => {
      fx.data.state.irrigation = {...(fx.data.state.irrigation || {}), running: false, test: null, queue: [], stopping: false,
        today: [{zone: 1, at: "08:00", s: 60, origin: "program", completed: true, uncertain: false, effective_s: 60}],
        next: [], today_zones: [{zone: 1, s: 60}]};
      await abrir("riego");
      const manual = $('[data-riego="ahora"]');
      const hoy = $('[data-riego="hoy"]');
      const chip = $("[data-chip-riego]", manual);
      const cuenta = $("[data-hoy-cuenta]", hoy);
      const linea = $("[data-hoy-linea]", hoy);
      assert(manual && hoy && (manual.compareDocumentPosition(hoy) & Node.DOCUMENT_POSITION_FOLLOWING), "Riego manual no queda antes de Hoy");
      assert(chip && cuenta && linea && /1 riego hoy/.test(cuenta.textContent) && linea.textContent.includes("08:00"), "falta chip, cuenta o línea: " + (cuenta && cuenta.textContent));
      fx.data.state.irrigation.running = true;
      fx.data.state.irrigation.stage = "pumping";
      fx.data.state.irrigation.confirmed = true;
      fx.data.state.irrigation.remaining_s = 40;
      fx.data.state.irrigation.zone = 1;
      fx.data.state.irrigation.today = [
        {zone: 1, at: "09:15", s: 60, origin: "program", completed: true, uncertain: false, effective_s: 60},
        {zone: 1, at: "10:00", s: 30, origin: "manual", completed: true, uncertain: false, effective_s: 30}];
      await until(() => /2 riegos hoy/.test($("[data-hoy-cuenta]", hoy)?.textContent || "") && $("[data-hoy-linea]", hoy)?.textContent.includes("09:15") && /Regando/.test($("[data-chip-riego]", manual)?.textContent || ""), "la actualización en el lugar", 4000);
      assert($("[data-chip-riego]", manual) === chip, "reemplazó el chip");
      assert($("[data-hoy-cuenta]", hoy) === cuenta, "reemplazó la cuenta");
      assert($("[data-hoy-linea]", hoy) === linea, "reemplazó la línea");
      assert($('[data-riego="ahora"]') === manual && $('[data-riego="hoy"]') === hoy, "reemplazó las tarjetas");
      assert(manual.compareDocumentPosition(hoy) & Node.DOCUMENT_POSITION_FOLLOWING, "al regar, Hoy pasó delante");
    });
  } finally { STATE_MS = ms0; }
});

await test("riego: el foco se mira después del sondeo y una confirmación abierta no se repinta", async () => {
  const ms0 = STATE_MS;
  STATE_MS = 400;
  try {
    await conRiego(async () => {
      await abrir("riego");
      const manual = await until(() => $('[data-riego="ahora"]'), "la tarjeta manual");
      const input = $("input", manual);
      const f = window.fetch;
      let gate = null;
      window.fetch = (u, o) => !o?.method && String(u).includes("/cp/api/state")
        ? new Promise((resolve) => { gate = () => resolve(f(u, o)); })
        : f(u, o);
      try {
        await until(() => gate, "el sondeo en vuelo", 4000);
        input.focus();
        const soltar = gate;
        gate = null;
        soltar();
        await sleep(120);
        assert(input.isConnected && document.activeElement === input, "el sondeo que ya había salido sacó el foco");
      } finally { window.fetch = f; }
      const ancla = $("button", manual);
      let cerrada = false;
      const pregunta = confirmarAqui(ancla, "¿Seguir con el riego?", "Seguir");
      pregunta.then(() => { cerrada = true; });
      await until(() => $("[data-confirmar]"), "la pregunta");
      await sleep(900);
      assert($("[data-confirmar]") && ancla.isConnected && !cerrada, "el sondeo cerró la confirmación");
      $("[data-confirmar] .ghost")?.click();
      await pregunta;
    });
  } finally { STATE_MS = ms0; }
});

await test("riego instalación: Parar prueba sigue presente con un campo enfocado", async () => {
  const ms0 = STATE_MS;
  STATE_MS = 400;
  try {
    await conRiego(async (fx) => {
      await abrir("riego-config/instalacion");
      const probar = await until(() => $('[data-riego="probar"]'), "Probar salidas");
      const input = $("input", probar);
      assert(input, "falta el campo de segundos");
      input.focus();
      fx.data.state.irrigation = {...(fx.data.state.irrigation || {}), test: {kind: "zone", zone: 1, remaining_s: 12}, running: false, queue: []};
      const parar = await until(() => $$("button", probar).find((b) => b.textContent === "Parar prueba" && visible(b)), "Parar prueba visible", 4000);
      assert(parar && input.isConnected && document.activeElement === input, "Parar prueba faltó o el campo perdió el foco");
      assert(/12/.test(probar.textContent), "no actualizó el tiempo de la prueba: " + probar.textContent);
    });
  } finally { STATE_MS = ms0; }
});

await test("riego programas: guardar manda la zona editada y no revierte la otra", async () => {
  await conRiego(async (fx) => {
    fx.data["irrigation/programs"] = {zones: [
      {zone: 1, enabled: true, unit: "s", flow_ml_min: 0, prime_s: 1, blocks: [{count: 1, amount: 10, start_min: 60, every_min: 60}]},
      {zone: 2, enabled: true, unit: "s", flow_ml_min: 0, prime_s: 4, blocks: [{count: 1, amount: 40, start_min: 90, every_min: 60}]}],
      programs_by_phase: false, phase_programs: {}};
    await abrir("riego-config");
    const otra = fx.data["irrigation/programs"].zones.find((z) => z.zone === 2);
    otra.blocks[0].amount = 77;
    otra.prime_s = 9;
    const zona = await until(() => $('[data-zona="1"]'), "la zona 1");
    const editor = $("details.editor", zona);
    if (editor) editor.open = true;
    await escribir(campo(zona, "Cantidad (s o ml por riego)"), 15);
    const pidio = [];
    fx.interceptar = (path, body) => {
      if (path === "irrigation/programs") { pidio.push(structuredClone(body)); return fx.json({ok: true}); }
      return null;
    };
    await clic(boton(zona, "Guardar"));
    await until(() => pidio.length > 0, "el POST");
    const z1 = pidio[0].zones.find((z) => z.zone === 1);
    const z2 = pidio[0].zones.find((z) => z.zone === 2);
    assert(z1 && z1.blocks[0].amount === 15 && z1.prime_s === 1, "la zona editada no salió como está en pantalla: " + JSON.stringify(z1));
    assert(z2 && z2.blocks[0].amount === 77 && z2.prime_s === 9, "revirtió la zona que otro celular cambió: " + JSON.stringify(z2));
  });
});

await test("gráficos: con el puntero abajo no se reemplaza el SVG y el análisis queda montado", async () => {
  await conHistoria(completa, async () => {
    await hastaGrafico(2);
    const svg = $("svg.grafico-u");
    const analisis = $("[data-history-analysis]");
    assert(svg && analisis, "falta el gráfico o el análisis");
    svg.dispatchEvent(new PointerEvent("pointerdown", {bubbles: true, pointerId: 1, clientX: 40, clientY: 40, button: 0}));
    await clic(chipSenal("clima/rh"));
    assert($("svg.grafico-u") === svg, "reemplazó el SVG con el puntero abajo");
    assert($("[data-history-analysis]") === analisis, "rearmó el análisis al mover la selección");
    svg.dispatchEvent(new PointerEvent("pointerup", {bubbles: true, pointerId: 1, clientX: 40, clientY: 40, button: 0}));
    await sleep(40);
    assert($("svg.grafico-u") !== svg, "al soltar no redibujó la selección nueva");
    assert($("[data-history-analysis]") === analisis, "soltar el puntero rearmó el análisis");
  });
});

await test("gráficos: con rango fijo redibuja sólo si cambian datos, selección o ancho", async () => {
  const ms0 = STATE_MS;
  STATE_MS = 300;
  const menos = (valor, horas) => {
    const [fecha, hora] = valor.split("T");
    const [Y, M, D] = fecha.split("-").map(Number);
    const [hh, mm] = hora.split(":").map(Number);
    const t = new Date(Y, M - 1, D, hh - horas, mm);
    const p = (n) => String(n).padStart(2, "0");
    return t.getFullYear() + "-" + p(t.getMonth() + 1) + "-" + p(t.getDate()) + "T" + p(t.getHours()) + ":" + p(t.getMinutes());
  };
  try {
    await conHistoria((p) => {
      const body = completa(p).body;
      if (!p.explicit) return {body};
      return {body: {...body, range_mode: "explicit-v1", from: p.from, to: p.to, bucket_s: Math.max(60, body.bucket_s || 60)}};
    }, async () => {
      await hastaGrafico(2);
      const hasta = $("[data-history-to]");
      $("[data-history-from]").value = menos(hasta.value, 2);
      await clic($("[data-apply-history-range]"));
      await until(() => $("[data-fixed-range-badge]") && !$("[data-fixed-range-badge]").hidden, "el rango fijo", 6000);
      const svg = $("svg.grafico-u");
      const analisis = $("[data-history-analysis]");
      await sleep(800);
      assert($("svg.grafico-u") === svg, "el rango fijo reemplazó el SVG sin datos nuevos");
      assert($("[data-history-analysis]") === analisis, "el rango fijo rearmó el análisis");
      // La app redibuja con el resize de la ventana: el test achica el contenedor y lo avisa igual.
      $(".grafico").style.width = "280px";
      window.dispatchEvent(new Event("resize"));
      await sleep(800);
      try {
        assert($("svg.grafico-u") !== svg, "no redibujó al cambiar el ancho");
        assert($("[data-history-analysis]") === analisis, "cambiar el ancho rearmó el análisis");
      } finally {
        $(".grafico").style.width = ""; window.dispatchEvent(new Event("resize"));
        // limpiarGrafico no vuelve al rango vivo: sin esto, el test siguiente arranca con el rango fijo.
        await clic($("[data-live-history-range]"));
      }
    });
  } finally { STATE_MS = ms0; }
});

await test("gráficos: la línea de transición día/noche contrasta al menos 3:1 en claro y oscuro", async () => {
  const temaAntes = document.documentElement.getAttribute("data-theme");
  // El fondo del ciclo con el CSS real: un SVG .grafico-u montado en la página, dibujado con la utilidad del gráfico.
  const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
  svg.setAttribute("class", "grafico-u");
  document.body.append(svg);
  try {
    const contexts = [{at: 0, utc_offset_s: 0, phase: {name: "vege", lights_on: "00:02", light_minutes: 2}, controllers: []}];
    graficosApp.utilidades.dibujarFondoCiclo(svg, graficosApp.utilidades.cicloDeContextos(contexts, {from: 60, to: 300}), (t) => t, 0, 240, 100);
    const linea = $(".cambio-ciclo", svg), dia = $(".fondo-ciclo-dia", svg), noche = $(".fondo-ciclo-noche", svg);
    assert(linea && dia && noche, "falta la línea o los fondos de día y de noche");
    for (const tema of ["light", "dark"]) {
      document.documentElement.setAttribute("data-theme", tema);
      const trazo = colorPintado(linea, "stroke");
      const cDia = contrasteUx(trazo, getComputedStyle(dia).fill);
      const cNoche = contrasteUx(trazo, getComputedStyle(noche).fill);
      assert(cDia >= 3 && cNoche >= 3, tema + ": día " + cDia.toFixed(2) + " noche " + cNoche.toFixed(2) + " trazo " + trazo);
    }
  } finally {
    svg.remove();
    if (temaAntes === null) document.documentElement.removeAttribute("data-theme");
    else document.documentElement.setAttribute("data-theme", temaAntes);
  }
});
