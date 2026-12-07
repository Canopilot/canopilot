// riego sin funciones asignadas y descarte explícito del horario en Fases.
await test("riego: orienta al nodo agregado sin funciones y enlaza su ficha", async () => {
  const id = "riego/cuarto %1";
  const devices = {devices: [{id, label: "Riego del cuarto", status: "confirmed", kind: "riego", links: [], settings: []}]};
  await conEstado((s) => { s.outputs = []; s.irrigation.running = false; }, async () => {
    const nota = $('[data-riego="ahora"]');
    assert(nota.textContent.includes("Configurar salidas") && nota.textContent.includes("Bomba") && nota.textContent.includes("Zona"), "falta explicar cómo asignar las funciones de riego");
    const enlace = $("a", nota);
    assert(enlace?.getAttribute("href") === "#dispositivos/" + encodeURIComponent(id), "no enlaza al nodo agregado");
    assert(enlace.textContent.includes("Riego del cuarto"), "el enlace no nombra al equipo");
    assert(!$("button", nota), "la orientación ofrece órdenes de riego");
  }, "riego", {devices});
});

await test("riego: sin nodo orienta a Equipos sin inventar uno", async () => {
  await conEstado((s) => { s.outputs = []; s.irrigation.running = false; }, async () => {
    const nota = $('[data-riego="ahora"]');
    assert($("a", nota)?.getAttribute("href") === "#dispositivos?alta=riego", "falta el acceso al alta");
  }, "riego", {devices: {devices: []}});
});

await test("fases: Descartar restaura el horario sin guardar ni salir", async () => {
  await abrir("fases");
  const hora = $('#app input[type="time"]:not(:disabled)');
  assert(hora, "falta un horario editable");
  const guardado = hora.value;
  const fetchPrevio = window.fetch, posts = [];
  window.fetch = (u, o) => {
    if (o?.method && o.method !== "GET") posts.push(String(u));
    return fetchPrevio(u, o);
  };
  try {
    await escribir(hora, guardado === "06:30" ? "07:30" : "06:30");
    const barra = $(".barra-guardar");
    const descartar = $$("button", barra).find((b) => b.textContent === "Descartar");
    assert(descartar && visible(descartar), "falta Descartar junto a Guardar cambios");
    await clic(descartar);
    await until(() => $('#app input[type="time"]') !== hora && !$(".cargando"), "restaurar el horario");
    assert($('#app input[type="time"]').value === guardado, "no restauró el horario guardado");
    assert(location.hash === "#fases", "Descartar salió de Fases");
    assert(!pendiente || !pendiente(), "quedaron cambios pendientes");
    assert(posts.length === 0, "Descartar envió escrituras: " + posts.join(", "));
  } finally { pendiente = null; window.fetch = fetchPrevio; }
});
