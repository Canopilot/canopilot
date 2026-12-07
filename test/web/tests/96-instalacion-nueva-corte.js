// instalación nueva (fase sin elegir) y el corte de alimentación con panel en lugar de window.confirm.
await test("instalación nueva: la fase sale Sin elegir, no como elegida", async () => {
  await conEstado((s) => {
    s.phase = "vege";
    s.phase_progress = {started_on: null, day: null, week: null};
    s.cycle = {started_on: null, day: null, week: null, entries: []};
  }, async () => {
    const linea = $(".phase-line"), card = linea && linea.closest(".phase-card");
    // Estado dice lo mismo que Fases: la fase, «sin fecha de inicio» y cómo empezar.
    assert(card && /sin fecha de inicio/.test(card.textContent) && /Empezar ciclo hoy/.test(card.textContent), "la fase de la instalación nueva dice «" + (card ? card.textContent.trim() : "nada") + "»");
  }, "estado");
});

await test("fase elegida con fecha: sigue diciendo el nombre de la fase", async () => {
  await conEstado((s) => {
    s.phase = "vege";
    s.phase_progress = {started_on: "2026-11-01", day: 25, week: 4};
    s.cycle = {started_on: "2026-11-01", day: 25, week: 4, entries: []};
  }, async () => {
    const linea = $(".phase-line b");  // al lado va el fotoperíodo («18:6»), aparte del nombre
    assert(linea && linea.textContent.trim() === "Vegetativo", "la fase elegida dice «" + (linea ? linea.textContent.trim() : "nada") + "»");
  }, "estado");
});

// El «Historial (1)» de la instalación nueva se corta en el master (sin registro previo no anota el arranque):
// test/test_historial_reinicio.cpp, «instalación nueva: sin registro previo…».

await test("corte de alimentación: pide confirmación en un panel, sin window.confirm", async () => {
  const posts = [], preguntas = [];
  const f0 = window.fetch, confirm0 = window.confirm;
  window.fetch = (u, o) => {
    if (o && o.method === "POST" && String(u).includes("/cp/api/light/maintenance")) {
      posts.push(JSON.parse(o.body));
      return Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}}));
    }
    return f0(u, o);
  };
  window.confirm = (m) => { preguntas.push(m); return true; };
  let alimento = null;
  try {
    luzVigente = {power: {key: "pot/lamparas", maintenance: false}};
    alimento = manualControls({key: "pot/lamparas", on: true, observed: true, manual: true, owner: "manual", cause: ""}, async () => {}, []);
    document.body.append(alimento);
    const cortar = () => $$("button", alimento).find((b) => b.textContent === "Cortar alimentación (mantenimiento)");
    assert(cortar(), "no está el botón «Cortar alimentación (mantenimiento)»");
    await clic(cortar());
    await sleep(80);
    assert(!preguntas.length, "el corte todavía usa window.confirm: «" + preguntas.join(" | ") + "»");
    const panel = $("[data-corte-panel]", alimento);
    assert(panel && visible(panel), "al pedir el corte no aparece el panel de confirmación");
    assert(panel.textContent.includes("¿Cortar la alimentación hasta Reanudar?"), "el panel no dice el impacto: «" + panel.textContent + "»");
    assert(!posts.length, "pedir el corte ya mandó un POST antes de confirmar: " + JSON.stringify(posts));
    await clic($$("button", panel).find((b) => b.textContent === "Cancelar"));
    assert(panel.hidden && !posts.length, "cancelar no cierra el panel, o mandó algo: " + JSON.stringify(posts));
    await clic(cortar());
    await until(() => visible($("[data-corte-panel]", alimento)), "el panel al volver a pedir el corte");
    await clic($$("button", $("[data-corte-panel]", alimento)).find((b) => b.textContent === "Confirmar corte"));
    await until(() => posts.some((p) => p.on === true), "confirmar el corte no mandó on:true: " + JSON.stringify(posts));
  } finally {
    alimento?.remove();
    window.fetch = f0; window.confirm = confirm0; luzVigente = null;
  }
});
