// Luces: plan, pedido e informado por separado, por salida asignada, y la causa del próximo evento.
  const salidaLuz = (key, extra = {}) => ({key, on: true, observed: true, manual: false, owner: "", cause: "", ...extra});
  const lucesCadena = (light, outputs) => getsLuces({devices: [dimmer()], outputs,
    light: {state: "on", mode: "schedule", level_pct: 80, phase_level_pct: 80, phase_override_pct: null, next_off_s: 3600,
      power: {key: "pot/fuente", maintenance: false}, ...light}});
  const filaCadena = (id) => plano($(`[data-luces-cadena] [data-cadena="${id}"]`)?.textContent);

  await test("luces: plan, pedido e informado por salida y la causa del próximo evento", () => abrirLuces(lucesCadena({}, [
    salidaLuz("pot/dim", {command: {on: true, level: 80, cause: "fase"}, effective_command: {on: true, level: 80},
      reported: {on: true, on_age_s: 4, level: 78, level_age_s: 4}}),
    salidaLuz("pot/fuente", {command: {on: true, cause: "fase"}, effective_command: {on: true},
      reported: {on: null, on_age_s: null}, last_reported: {on: true, on_age_s: 900}})]), async () => {
    const cadena = await until(() => $("[data-luces-cadena]:not([hidden])"), "la cadena de Luces");
    assert(/06:00/.test(filaCadena("plan")) && /80 %/.test(filaCadena("plan")), "plan: " + filaCadena("plan"));
    assert(/Pedido: 80 %/.test(filaCadena("dimmer")) && /Informa: 78 %/.test(filaCadena("dimmer")), "dimmer: " + filaCadena("dimmer"));
    assert(/Pedido: Prendida/.test(filaCadena("alimentacion")) && /Último informe: Prendida/.test(filaCadena("alimentacion")),
      "alimentación con el nodo mudo: " + filaCadena("alimentacion"));
    assert(/^Próximo\s*Horario: apagan en 1 h/.test(filaCadena("proximo")), "próximo: " + filaCadena("proximo"));
    assert(cadena.closest(".luces-ahora"), "la cadena no está en Ahora");
  }));

  await test("luces: mantenimiento y sensor dicen la causa del próximo evento", async () => {
    const dim = salidaLuz("pot/dim", {command: {on: true, level: 80}, effective_command: {on: true, level: 80}, reported: {on: true, on_age_s: 2, level: 80, level_age_s: 2}});
    await abrirLuces(lucesCadena({power: {key: "pot/fuente", maintenance: true, resume_in_s: 600}}, [dim]), async () => {
      await until(() => /Mantenimiento: vuelve en 10 min/.test(filaCadena("proximo")), "mantenimiento con retorno: " + filaCadena("proximo"));
      assert(/Pedido: sin orden/.test(filaCadena("alimentacion")) && /Informa: sin dato/.test(filaCadena("alimentacion")),
        "alimentación sin salida en el estado: " + filaCadena("alimentacion"));
    });
    await abrirLuces(lucesCadena({mode: "sensor"}, [dim]), async () => {
      await until(() => /Sensor: según la luz medida/.test(filaCadena("proximo")), "sensor: " + filaCadena("proximo"));
    });
  });
