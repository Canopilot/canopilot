// La cobertura de una métrica cuenta puntos, no sensores.
await test("estado: la cobertura parcial se rotula en puntos", async () => {
  await conEstado((s) => {
    if (!Array.isArray(s.controllers) || !s.controllers.length) s.controllers = [{id: "hr", variable: "rh"}];
    const c = s.controllers.find((x) => x.variable === "rh") || s.controllers[0];
    Object.assign(c, {value: 55, variable: "rh", target: 60, active: true, no_data: false, why: "in_band", members: {used: 1, expected: 3}});
  }, async () => {
    const m = await until(() => $(".metric.rh .members"), "el aviso de cobertura");
    assert(m.textContent.includes("1 de 3 puntos"), "no dice puntos: " + m.textContent);
    assert(!m.textContent.includes("sensores"), "sigue diciendo sensores: " + m.textContent);
  });
});
