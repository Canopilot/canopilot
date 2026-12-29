await test("la tarjeta muestra un solo Configurar salidas, el de su zona de salidas", async () => {
  const pot = {
    id: "potliv6", label: "Potencia", name: "potliv6", driver: "esphome", kind: "potencia", room: "Sala",
    status: "confirmed", host: "192.0.2.76", port: 80, settings: [], user: "", auth: false,
    seen: ["switch/Salida 1"], links: [],
  };
  await conEstado(() => {}, async () => {
    const tarjeta = $('[data-device-id="potliv6"]');
    const visibles = $$("a,button", tarjeta).filter((el) => el.textContent.trim() === "Configurar salidas" && visible(el));
    assert(visibles.length === 1 && visibles[0].matches("[data-configurar-salidas]"),
      "botones: " + visibles.map((el) => el.tagName + "." + el.className).join(" | "));
  }, "dispositivos", {devices: {devices: [pot]}});
});
