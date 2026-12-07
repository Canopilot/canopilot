// Lo que Estado y el ambiente muestran.

const FASES_142 = {active: "vege", phases: [{name: "vege", lights_on: "06:00", light_minutes: 720, day: {temp: 24, rh: 60}, night: {temp: 20, rh: 60}}]};

await test("Empezar ciclo hoy va en su propia línea y tiene área de toque de 40 px o más", () => conEstado((s) => {
  s.phase_progress = {started_on: null, day: null, week: null};
}, async () => {
  const linea = await until(() => $(".phase-line"), "la línea de fase");
  const b = $("b", linea);
  const enlace = $$("button", linea.closest(".phase-card")).find((a) => a.textContent.trim() === "Empezar ciclo hoy");
  assert(b && enlace, "falta la fase o el enlace Empezar ciclo hoy");
  const rb = b.getBoundingClientRect(), re = enlace.getBoundingClientRect();
  assert(re.top >= rb.bottom - 1, "Empezar ciclo hoy va en la misma línea que la fase");
  assert(re.height >= 40, "Empezar ciclo hoy mide " + Math.round(re.height) + " px de alto: poca área de toque");
}, "estado", {phases: FASES_142}));

await test("humedad en objetivo de fase sin ambiente, bajo el objetivo, dice Objetivo de la fase · sin control en neutro", () => conEstado((fx) => {
  fx.controllers = [];
  fx.sensors = [{key: "clima/rh", value: 50, age_s: 2}];
}, async () => {
  const m = await until(() => $(".metric.rh"), "la tarjeta de humedad");
  assert((() => { const b = $(".sin-control", m); if (!b || b.tagName !== "BUTTON") return false; b.click(); const ok = /Armar ambiente/.test($(".motivo-alerta", m)?.textContent || ""); b.click(); return ok && !$(".motivo-alerta", m); })(), "la humedad sin ambiente no lleva el ⚠ sin control: «" + m.innerText + "»");
  assert(m.dataset.estado !== "ok", "bajo el objetivo se lee en objetivo: «" + m.innerText + "»");
}, "estado", {phases: FASES_142}));

await test("VPD alto con un Humidificador existente fuera del ambiente dice que no está en el ambiente y ofrece sumarlo", () => conEstado((fx) => {
  fx.controllers = [{id: "vpd-prueba", name: "VPD sala", variable: "vpd", value: 1.22, target: 1, why: "out_of_band", members: {used: 2, expected: 2}}];
  fx.sensors = [{key: "clima/vpd", value: 1.22, age_s: 1}, {key: "clima/temp", value: 25, age_s: 1}, {key: "clima/rh", value: 60, age_s: 1}];
  fx.outputs = [...(fx.outputs || []), {key: "clima/humidificador", role: "humidificador", on: false, observed: false}];
}, async () => {
  const card = await until(() => $(".metric.vpd"), "la tarjeta de VPD");
  assert(card.textContent.includes("El Humidificador no está en el ambiente · Sumarlo"), "no dice que el Humidificador está fuera del ambiente: " + card.textContent);
  assert(!card.textContent.includes("No hay equipo para subir la humedad"), "sigue diciendo que no hay equipo: " + card.textContent);
}, "estado", {controllers: {controllers: [{id: "vpd-prueba", name: "VPD sala", variable: "vpd", band: 0.1, source: {op: "average", points: ["clima", "otro"]}, outputs: []}]}}));

await test("CO₂ sin objetivo no dice En rango", () => conEstado((fx) => {
  fx.controllers = [co2Vivo({target: null, why: "no_target"})];
}, async () => {
  const m = await until(() => $(".metric.co2"), "la tarjeta de CO₂");
  assert(!/En rango/.test(m.innerText), "CO₂ sin objetivo dice En rango: «" + m.innerText + "»");
}, "estado", {phases: FASES_142}));

// Un chip de CO₂ (scd4x_44) se nombra «CO₂» por su magnitud: con la marca «CO₂» da «CO₂ CO₂».
await test("la fuente de CO₂ en el selector del ambiente dice «<equipo> · CO₂», no «CO₂ CO₂»", () => conEstado((fx) => {
  sinCo2(fx);
  fx.sensors.push({key: "clima/scd4x_44/co2", value: 812.4, age_s: 1});
  fx.controllers.push(co2Vivo());
}, async () => {
  const c = await until(() => $('[data-control="gas"]'), "el ambiente de CO₂");
  const ed = $("details.editor", c); if (ed) ed.open = true;
  const fuentes = $$("label[data-punto]", c).map((l) => l.textContent.replace(/\s+/g, " ").trim()).filter((t) => /CO₂/.test(t));
  assert(fuentes.length, "el selector no muestra fuentes de CO₂");
  assert(fuentes.every((t) => / · CO₂/.test(t) && !/CO₂ CO₂/.test(t)), "la fuente no dice «<equipo> · CO₂»: " + fuentes.join(" | "));
}, "controladores", {controllers: {controllers: [{id: "gas", variable: "co2", enabled: true, source: {op: "single", points: ["clima"]}, band: 100, targets: [], outputs: [{role: "co2_valvula", direction: "raises"}], pulse_s: 5, wait_s: 120}]}}));

// Un Clima confirmado con luz antes que temperatura en el estado: la guía de asignar lee la primera, la luz.
const CLIMA_142 = {id: "clima", status: "confirmed", kind: "clima", room: "cuarto", driver: "esphome", host: "127.0.0.1", port: 9310,
  seen: [], settings: [], units: {}, links: [
    {entity: "sensor/Luz clima", key: "clima/lux", role: ""},
    {entity: "sensor/Temperatura clima", key: "clima/temp", role: ""},
    {entity: "sensor/Humedad clima", key: "clima/rh", role: ""}]};
await test("la primera lectura de Clima muestra la temperatura antes que la luz", () => conEstado((fx) => {
  fx.outputs = [];
  fx.controllers = [];
  fx.sensors = [{key: "clima/lux", value: 30000, age_s: 1}, {key: "clima/temp", value: 24.5, age_s: 1}, {key: "clima/rh", value: 60, age_s: 1}];
}, async () => {
  const guia = await until(() => $("[data-arranque-paso='asignar']"), "la guía de asignar una salida");
  // La lectura nombra el equipo del que viene; este Clima no tiene rótulo, así que va su ID («clima»).
  assert(/Primera lectura de clima · 24[.,]5/.test(guia.textContent), "la primera lectura no es la temperatura: «" + guia.textContent.replace(/\s+/g, " ").trim() + "»");
}, "estado", {devices: {devices: [CLIMA_142]}, phases: FASES_142}));

await test("«Quedan pendientes, listados abajo» sólo si la lista de pendientes está en pantalla", () => conEstado(() => {}, async () => {
  const guia = $("[data-arranque-paso]");
  if (!guia || !/Quedan pendientes, listados abajo/.test(guia.textContent)) return;
  assert($("[data-arranque-reglas]") || $("[data-arranque-atajos]"), "dice listados abajo y no hay lista en pantalla");
}));
