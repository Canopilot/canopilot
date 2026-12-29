// Estado y Fases dicen lo mismo de la fase sin fecha de inicio, y la humedad sin ambiente que la controle no se lee como «En objetivo».
// Sólo lectura: los GET de estado y fases se interceptan con conEstado; no hay POST contra el master.

const FASES_81 = {active: "vege", phases: [{name: "vege", lights_on: "06:00", light_minutes: 720, day: {temp: 24, rh: 60}, night: {temp: 20, rh: 60}}]};

await test("fase sin fecha de inicio: Estado dice Vegetativo · sin fecha de inicio y «Empezar ciclo hoy» lo empieza ahí", () => conEstado((s) => {
  s.phase = "vege";
  s.phase_progress = {started_on: null, day: null, week: null};
  s.cycle = {started_on: null, day: null, week: null, entries: []};
}, async () => {
  const linea = $(".phase-line");
  assert(linea && $("b", linea) && $("b", linea).textContent.trim() === "Vegetativo", "la línea de fase no dice Vegetativo: «" + (linea ? linea.textContent.trim() : "nada") + "»");
  assert(/sin fecha de inicio/.test(linea.closest(".phase-card").textContent), "falta «sin fecha de inicio»: «" + linea.closest(".phase-card").textContent.trim() + "»");
  const boton = $$("button", linea.closest(".phase-card")).find((a) => a.textContent.trim() === "Empezar ciclo hoy");
  assert(boton, "falta el botón «Empezar ciclo hoy»");
  await conActivar(async (enviados) => {
    await clic(boton);
    // «Empezar ciclo hoy» revisa antes el efecto; el pedido sale al confirmar.
    await clic(await until(() => $("[data-iniciar-resumen]:not([hidden]) [data-iniciar-confirmar]"), "la confirmación de empezar el ciclo"));
    await until(() => enviados.length === 1, "el pedido de phases/activate");
    assert(enviados[0].name === "vege" && enviados[0].new_cycle === true, "no empieza el ciclo de la fase activa: " + JSON.stringify(enviados[0]));
  });
}));

// Fases ya no repite «sin fecha de inicio» en la tarjeta de la fase: la pide la nota del ciclo, con el automático encendido.
await test("Fases dice lo mismo: la fase activa sin fecha de inicio dice Activa, y con automático el ciclo pide la fecha", () => conEstado((s) => {
  s.phase = "vege";
  s.phase_progress = {started_on: null, day: null, week: null};
}, async () => {
  const resumen = $$(".fase-ajustes details.fase > summary").find((x) => /Vegetativo/.test(x.textContent));
  assert(resumen, "Fases no muestra la tarjeta Vegetativo");
  const cab = $(".cab", resumen);
  assert(cab && /Activa/.test(cab.textContent), "la fase activa no dice Activa: «" + (cab ? cab.textContent.trim() : "nada") + "»");
  const nota = $("#fases-automatic-nota");
  assert(nota && /Falta fecha de inicio/.test(nota.textContent), "con automático, el ciclo no pide la fecha de inicio: «" + (nota ? nota.textContent.trim() : "nada") + "»");
}, "fases", {phases: {...FASES_81, automatic: true}}));

await test("humedad en objetivo de fase sin ambiente que la controle dice Sin control (enlace a crear ambiente) y el objetivo de la fase", () => conEstado((fx) => {
  fx.controllers = [];
  fx.sensors = [{key: "clima/rh", value: 60, age_s: 2}];
}, async () => {
  const m = $(".metric.rh");
  assert(m, "no hay tarjeta de humedad");
  assert(/Objetivo de (día|noche) 60\u00a0%/.test(m.textContent) && m.dataset.estado === "neutral", "la humedad sin ambiente dice: «" + m.textContent + "» (" + m.dataset.estado + ")");
  const enlace = $(".sin-control", m);
  assert(enlace && /sin control/i.test(enlace.getAttribute("aria-label")), "falta el ⚠ sin control");
  assert((() => { const b = $(".sin-control", m); if (!b || b.tagName !== "BUTTON") return false; b.click(); const ok = /Armar ambiente/.test($(".motivo-alerta", m)?.textContent || ""); b.click(); return ok && !$(".motivo-alerta", m); })(), "tocar «sin control» no abre el motivo con Armar ambiente");
}, "estado", {phases: FASES_81}));
