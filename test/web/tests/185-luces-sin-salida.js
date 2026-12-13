await test("sin salida de luz dice el horario de la fase, y la alimentación ofrece Automática y Ninguna", async () => {
  await conEstado((fx) => {
    fx.phase = "vege";
    fx.outputs = [];
    fx.light = {state: "off", mode: "schedule", next_on_s: 14000, level_pct: null, power: {preparing: false}};
  }, async () => {
    const quien = $("[data-quien]");
    assert(quien && !quien.hidden, "falta el estado de luces");
    assert(!/prenden en/.test(quien.textContent), "sigue diciendo que prenden: " + quien.textContent);
    assert(/06:00/.test(quien.textContent), "no dice el horario de la fase: " + quien.textContent);
    const auto = $("[data-alimentacion] option[value='']");
    assert(auto && /^Automática: el grupo «Lámparas», si hay uno$/.test(auto.textContent), "la opción: " + (auto && auto.textContent));
    const ninguna = $("[data-alimentacion] option[value='-']");
    assert(ninguna && /^Ninguna: el master no la maneja$/.test(ninguna.textContent), "falta «Ninguna»: " + (ninguna && ninguna.textContent));
  }, "luces", {
    phases: {active: "vege", phases: [{name: "vege", lights_on: "06:00", light_minutes: 1080, day: {}, night: {}}]},
    devices: {devices: []},
  });
});
