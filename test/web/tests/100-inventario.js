await test("inventario: la ficha cuenta los bornes actuales y conserva el ausente marcado", async () => {
  const equipo = {id: "potencia-regrabada", name: "Potencia regrabado", status: "confirmed", driver: "esphome", kind: "potencia",
    host: "192.0.2.40", port: 80, last_seen_age_s: 1, silent: false, settings: [],
    seen: ["switch/Salida 6", "switch/Salida 8"],
    links: [{entity: "light/Luces dim", key: "potencia-regrabada/luces", role: "luz", present: false}],
    inventory: {known: true, missing: ["light/Luces dim"], new_outputs: ["switch/Salida 6", "switch/Salida 8"]}};
  await conEstado((fx) => {
    fx.outputs = [{key: "potencia-regrabada/luces", on: true, observed: true}];
  }, async () => {
    const aviso = await until(() => $('[data-firmware-outputs="potencia-regrabada"]'), "aviso de firmware en Estado");
    assert(aviso.classList.contains("error"), "el aviso de Estado no quedó marcado en rojo");
    assert(!$('[data-salida="potencia-regrabada/luces"]'), "Estado conservó la salida desaparecida");
    await clic($("a", aviso));
    const card = await until(() => $('[data-device-id="potencia-regrabada"]'), "ficha del equipo");
    assert($('[data-firmware-outputs]', card)?.classList.contains("error"), "falta el aviso rojo en la ficha");
    assert($("summary", card).textContent.includes("2 salidas"), "el contador no cuenta los bornes reales");
    assert($('[data-inventory-missing]', card).textContent.includes("Luces dim (no existe)"), "la salida antigua quedó sin marca");
    assert(!$('[data-editor-fila="light/Luces dim"]', card) && $('[data-editor-fila="switch/Salida 8"]', card), "el editor ofrece un catálogo incorrecto");
  }, "estado", {devices: {devices: [equipo]}});
});
