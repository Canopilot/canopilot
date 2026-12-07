// Estado y Aire: un aviso, banda, clima, canopia, atajo junto a la baldosa y guardado parcial.
await test("el desacuerdo va sólo a Avisos y el chip verde exige confirmación", async () => {
  await conEstado((fx) => {
    fx.phase = "prueba";
    fx.light.state = "on";
    fx.sensors = [{key: "clima/temp", value: 24, age_s: 2}, {key: "clima/rh", value: 60, age_s: 2}, {key: "clima/vpd", value: 1.4, age_s: 2}];
    fx.controllers = [{id: "vpd", variable: "vpd", value: 1.4, target: 1.1, why: "demand", active: true}];
    fx.outputs = [
      {key: "prueba/deshumidificador", on: true, observed: false, manual: false, owner: "controlador", cause: "controlador:vpd (demand)"},
      {key: "prueba/extractor", on: true, observed: true, manual: false, owner: "controlador", cause: "controlador:vpd (demand)", role: "extractor"}
    ];
  }, async () => {
    const aviso = $('[data-aviso="salida-distinta:prueba/deshumidificador"]');
    assert(aviso && aviso.textContent.includes("Estado reportado distinto de la orden") && $("a", aviso).textContent === "Ver el equipo", "Avisos: " + (aviso ? aviso.textContent : "falta"));
    assert(!/estado reportado (ON|OFF) y la orden es/.test($(".salud")?.innerText || ""), "el banner sigue con ON/OFF");
    assert(!$(".metric.vpd .equipo-activo")?.textContent.includes("Deshumidificador"), "el deshumidificador sin confirmar sigue en verde");
    const chip = [...$$(".metric.vpd .equipo-activo")].find((c) => /Extractor/.test(c.textContent));
    assert(chip && chip.querySelector("svg").innerHTML === icono("aire").innerHTML, "el chip confirmado no usa el ícono de la salida");
    const fila = $$("details.salida").find((d) => d.dataset.key === "prueba/deshumidificador");
    const pill = $("summary [data-salida-estado]", fila);
    assert(pill.textContent === "Auto · ON" && !pill.classList.contains("ok"), "pastilla: " + pill.textContent + " " + pill.className);
  });
});

await test("En banda hoy, lápiz de temperatura y humedad que sigue al VPD", async () => {
  await conEstado((fx) => {
    fx.aire = {...(fx.aire || {}), enabled: true, mode: "phase", idle: "", output: "aire/aire", setpoint: 23, target: 24, temp: 24, equipment: {assistant: true, configured: true}};
    fx.sensors = [{key: "clima/temp", value: 24, age_s: 2}, {key: "clima/rh", value: 55, age_s: 2}, {key: "clima/vpd", value: 1.1, age_s: 2}];
    fx.controllers = [{id: "vpd", variable: "vpd", value: 1.1, target: 1.1, why: "in_band", active: true, band: 0.2}];
  }, async () => {
    const temp = $(".metric.temp");
    assert($(".editar-objetivo", temp)?.getAttribute("href") === "#aire", "el lápiz de temperatura no abre Aire");
    const rh = $(".metric.rh");
    assert(/sigue al VPD/.test(rh.textContent) && $("[data-objetivo]", rh) && !/≈/.test(rh.textContent), "humedad: " + rh.textContent);
    const banda = $(".metric.vpd [data-en-banda]");
    assert(banda && banda.textContent.includes("En banda hoy"), "falta el rótulo En banda hoy: " + (banda ? banda.textContent : "sin barra"));
  }, "estado", {controllers: {controllers: [{id: "vpd", variable: "vpd", enabled: true, band: 0.2, targets: [{phase: "prueba", day: 1.1, night: 1.1}], today: {day_in: 80, day_total: 100, night_in: 10, night_total: 100}}]}});
});

await test("Aire en español dice Planta y un mando fallido dice qué quedó", async () => {
  await abrir("aire");
  const rotulo = $("[data-aire-canopy]")?.parentElement?.textContent || "";
  assert(/Planta/.test(rotulo) && !/Canopy/.test(rotulo), "rótulo: " + rotulo);
});

await test("si un mando del aire falla, el aviso dice qué guardó el master y qué quedó pendiente", () => {
  const settings = [{entity: "number/Consigna", kind: "number", value: 24, min: 18, max: 28, step: 1},
    {entity: "select/Ventilador", kind: "select", value: "Baja", options: ["Auto", "Baja", "Media", "Alta"]}];
  return conEstado((fx) => {
    Object.assign(fx.aire, {output: "aire/aire", device: "aire", mode: "phase", idle: "", equipment: {device: "aire", assistant: true, configured: true}});
  }, async () => {
    const anterior = window.fetch;
    window.fetch = (url, o) => {
      const ruta = String(url).split("/cp/api/")[1];
      if (o?.method === "POST" && ruta === "devices/setting" && JSON.parse(o.body).entity === "select/Ventilador")
        return Promise.resolve(new Response(JSON.stringify({error: "el nodo no contestó"}), {status: 503, headers: {"Content-Type": "application/json"}}));
      if (o?.method === "POST" && (ruta === "settings" || ruta === "devices/setting"))
        return Promise.resolve(new Response("{\"ok\":true}"));
      return anterior(url, o);
    };
    try {
      await abrir("aire");
      const modo = $("[data-aire-modo]");
      modo.value = "manual";
      modo.dispatchEvent(new Event("change", {bubbles: true}));
      await sleep(60);
      const temp = $("[data-aire-manual*=Consigna]"), fan = $("[data-aire-manual*=Ventilador]");
      await escribir(temp, 25);
      fan.value = "Alta";
      fan.dispatchEvent(new Event("change", {bubbles: true}));
      await clic($(".barra-guardar button"));
      const aviso = await until(() => $$(".toast, .error-guardar").find((n) => /Quedó pendiente/.test(n.textContent)), "el aviso del mando pendiente");
      assert(/El master guardó el aire/.test(aviso.textContent) && /number\/Consigna/.test(aviso.textContent) && /select\/Ventilador/.test(aviso.textContent), aviso.textContent);
    } finally { window.fetch = anterior; }
  }, "aire", {devices: {devices: [{id: "aire", links: [], settings}], dados_de_baja: []}});
});

await test("la confirmación del atajo queda junto a la baldosa", () => conAtajos(async () => {
  await abrir("estado");
  await clic(botonAtajo("fumigar"));
  const panel = await until(() => $("[data-atajo-alcance]:not([hidden])"), "el panel del atajo");
  assert(panel.previousElementSibling === botonAtajo("fumigar") && panel.parentElement.classList.contains("atajos"), "el panel no quedó junto a la baldosa");
  assert(document.activeElement === panel, "el foco no fue al panel");
}));
