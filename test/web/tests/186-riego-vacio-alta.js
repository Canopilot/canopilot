await test("riego vacío: «Ir a Equipos» abre el alta si no hay ninguno", async () => {
  await conEstado(() => {}, async () => {
    const vacio = $("[data-riego-vacio]");
    const enlace = $("a", vacio);
    assert(enlace && enlace.textContent.trim() === "Ir a Equipos", "el botón: " + (enlace && enlace.textContent));
    assert((enlace.getAttribute("href") || "").includes("alta=riego"), "no abre el alta: " + enlace.getAttribute("href"));
    location.hash = enlace.getAttribute("href");
    go();
    const alta = await until(() => {
      const d = $("details.alta-editor");
      return d && d.open ? d : null;
    }, "el alta abierta");
    assert(campo(alta, "Tipo").value === "esphome", "el alta no quedó en ESPHome");
  }, "riego", {devices: {devices: []}});
  // Con equipos cargados va a la lista: ahí se abre el que controla el riego.
  await conEstado((s) => { s.outputs = []; s.irrigation.running = false; }, async () => {
    const enlace = await until(() => $("[data-riego-vacio] a"), "el riego vacío");
    assert(enlace.textContent.trim() === "Ir a Equipos" && enlace.getAttribute("href") === "#dispositivos", "con equipos: " + enlace.outerHTML);
  }, "riego", {devices: {devices: [{id: "clima4", label: "Clima", status: "confirmed", room: "Sala", driver: "esphome", kind: "clima", host: "127.0.0.1", port: 9313,
    seen: [], settings: [], links: [], silent: false, alive: true}]}});
});
