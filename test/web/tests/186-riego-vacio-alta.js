await test("riego vacío abre el alta y se llama Agregar el equipo de riego", async () => {
  await conEstado(() => {}, async () => {
    const vacio = $("[data-riego-vacio]");
    const enlace = $("a", vacio);
    assert(enlace && enlace.textContent.trim() === "Agregar el equipo de riego", "el botón: " + (enlace && enlace.textContent));
    assert((enlace.getAttribute("href") || "").includes("alta=riego"), "no abre el alta: " + enlace.getAttribute("href"));
    location.hash = enlace.getAttribute("href");
    go();
    const alta = await until(() => {
      const d = $("details.alta-editor");
      return d && d.open ? d : null;
    }, "el alta abierta");
    assert(campo(alta, "Tipo").value === "esphome", "el alta no quedó en ESPHome");
  }, "riego", {devices: {devices: []}});
});
