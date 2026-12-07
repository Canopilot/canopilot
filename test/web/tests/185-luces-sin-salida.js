await test("sin salida de luz dice el horario de la fase, y la alimentación nombra el relé", async () => {
  await conEstado((fx) => {
    fx.phase = "vege";
    fx.outputs = [];
    fx.light = {state: "off", mode: "schedule", next_on_s: 14000, level_pct: null, power: {preparing: false}};
  }, async () => {
    const quien = $("[data-quien]");
    assert(quien && !quien.hidden, "falta el estado de luces");
    assert(!/prenden en/.test(quien.textContent), "sigue diciendo que prenden: " + quien.textContent);
    assert(/06:00/.test(quien.textContent), "no dice el horario de la fase: " + quien.textContent);
    const ninguna = $("[data-alimentacion] option[value='']");
    assert(ninguna && /relé de alimentación/.test(ninguna.textContent), "la opción: " + (ninguna && ninguna.textContent));
    assert(ninguna && !/no la maneja/.test(ninguna.textContent), "sigue diciendo que no la maneja");
  }, "luces", {
    phases: {active: "vege", phases: [{name: "vege", lights_on: "06:00", light_minutes: 1080, day: {}, night: {}}]},
    devices: {devices: []},
  });
});
