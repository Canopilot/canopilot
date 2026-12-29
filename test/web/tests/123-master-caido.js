// Los estados conservados no deben afirmarse como actuales durante el corte.
await test("master caído suspende los avisos actuales y los recupera", async () => {
  const fetchOriginal = window.fetch;
  window.fetch = (u, o) => String(u).endsWith("/cp/api/alerts") ? Promise.resolve(new Response(JSON.stringify({active: [], history: []}))) : fetchOriginal(u, o);
  try { await conEstado((s) => {}, async () => {
    const f = window.fetch;
    const aviso = $(".avisos .empty");
    assert(aviso && /Sin alarmas activas/.test(aviso.textContent), "falta aviso vacío inicial");
    try {
      window.fetch = (u, o) => String(u).endsWith("/cp/api/state") ? Promise.reject(new TypeError("corte")) : f(u, o);
      try { await api("state"); } catch {}
      assert(!visible(aviso) || !/Sin alarmas activas/.test(aviso.textContent), "afirma avisos actuales sin master");
      window.fetch = f;
      await api("state");
      assert(visible(aviso) && /Sin alarmas activas/.test(aviso.textContent), "no recupera aviso");
    } finally { window.fetch = f; await api("state"); }
  }); } finally { window.fetch = fetchOriginal; }
});

await test("master caído suspende guía y contacto del equipo y los recupera", async () => {
  const f = window.fetch;
  const guia = h("section", {"data-vigente-master": ""}, "Primera salida verificada · coincide con la orden: Prendida");
  const equipo = h("div", {}, ...resumenEquipo({id: "clima", driver: "esphome", links: [], settings: [], silent: false, last_seen_age_s: 0}));
  $("#app").append(guia, equipo);
  const contacto = $("[data-vigente-master]", equipo);
  assert(/En línea/.test(contacto.textContent), "falta contacto inicial");
  try {
    window.fetch = (u, o) => String(u).endsWith("/cp/api/state") ? Promise.reject(new TypeError("corte")) : f(u, o);
    try { await api("state"); } catch {}
    assert(!visible(guia) && !visible(contacto), "persisten afirmaciones en presente");
    window.fetch = f; await api("state");
    assert(visible(guia) && visible(contacto), "no restauró afirmaciones al volver");
  } finally { window.fetch = f; guia.remove(); equipo.remove(); await api("state"); }
});

await test("cabecera identifica los equipos sin respuesta", async () => {
  const anterior = equiposRotulos;
  try {
    await conEstado((s) => { s.devices = {...s.devices, total: 2, responding: 0, pending: [], silent: ["clima1", "otro"]}; }, async () => {
      equiposRotulos = [{id: "clima1", label: "Clima principal"}];
      pintarFrescura();
      const texto = $("#frescura").textContent;
      assert(texto.includes("Clima principal") && /otro/i.test(texto) && /sin respuesta/.test(texto), "cabecera no identifica equipos: " + texto);
    });
  } finally { equiposRotulos = anterior; }
});
