  // Con la sonda replace, cambiar la dirección de un equipo confirmado conserva su id y sus enlaces: no hay impacto que
  // anunciar, y el panel «Al cambiar la dirección…» decía que sus puntos quedarían ausentes, que ya no es cierto.
  await test("integra: escribir otra IP en un confirmado no muestra un impacto de quitar el equipo", async () => {
    const d = {id: "nodo-276", label: "Nodo", name: "mdns-nodo", host: "192.0.2.1", port: 80, driver: "esphome", status: "confirmed", kind: "clima", user: "", auth: false,
      seen: ["sensor/Temperatura"], links: [{entity: "sensor/Temperatura", key: "nodo-276/temp", role: "", label: ""}], settings: [],
      remove_impact: {signals: ["nodo-276/temp"], outputs: [], virtuals: []}};
    const card = deviceCard(d, {prime_s: []}, () => {}, null);
    document.body.append(card);
    try {
      const editar = $("details.editar-equipo", card);
      await escribir(campo(editar, "IP"), "192.0.2.50");
      const texto = (editar.textContent || "").replace(/\s+/g, " ");
      assert(!/Al cambiar la dirección|quedarán ausentes/.test(texto), "anuncia un impacto que la sonda no tiene: " + texto.slice(0, 300));
    } finally { card.remove(); pendiente = null; }
  });
