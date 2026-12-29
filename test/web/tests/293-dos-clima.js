  // Con dos Clima representa la sala el primero, con un aviso que dice cuál; sin mezclas
  // todavía: si al primero le falta la humedad, la tarjeta queda sin dato en vez de tomar la del segundo.
  const r2Texto = (el) => (el?.innerText || el?.textContent || "").replace(/\s+/g, " ").trim();

  await test("con dos Clima Estado dice que representa la sala el primero y dónde está el otro", async () => {
    await conEstado((fx) => { fx.sensors = p13Sensores(); fx.controllers = []; }, async () => {
      const aviso = await until(() => $("[data-punto-sala]"), "el aviso de qué Clima representa la sala");
      assert(aviso.dataset.puntoSala === "clima-a/sht3x_44", "representa la sala otro punto: " + aviso.dataset.puntoSala);
      // No hay aviso aparte de cuál representa la sala: la cabecera nombra al que representa la sala
      // (asegurado abajo) y el otro Clima queda listado dentro de Más mediciones.
      const masMed = $$("summary.con-flecha").find((s) => /Más mediciones/.test(s.textContent))?.parentElement;
      assert(masMed && $$("h3", masMed).some((h3) => /entrada/i.test(h3.textContent)), "el otro Clima no aparece en Más mediciones: " + r2Texto(masMed));
      const elegido = $("[data-sensor-estado]").selectedOptions[0]?.textContent;
      assert(/canopia/i.test(elegido), "la cabecera no nombra al primero: " + elegido);
    }, "estado", {devices: p13Dos});
    await conEstado((fx) => { fx.sensors = p13Sensores().slice(0, 2); fx.controllers = []; }, async () => {
      await until(() => $(".metric"), "las mediciones");
      // La cabecera nombra siempre de dónde salen los números; con uno solo no hay otro que listar.
      assert($("[data-punto-sala]")?.dataset.puntoSala === "clima-a/sht3x_44" && !/entrada/i.test(r2Texto($("#app"))), "con un solo Clima nombra otro: " + r2Texto($(".point-head")));
    }, "estado", {devices: {devices: [p13Dos.devices[0]]}});
  });

  await test("sin mezclas: si al primer Clima le falta la humedad, la tarjeta no toma la del segundo", async () => {
    await conEstado((fx) => {
      fx.sensors = p13Sensores().map((x) => x.key === "clima-a/sht3x_44/rh" ? {...x, value: null} : x);
      fx.controllers = [];
    }, async () => {
      await until(() => $(".metric.rh"), "la tarjeta de humedad");
      assert(/24/.test(r2Texto($(".metric.temp .valor"))), "la temperatura no es la del primero: " + r2Texto($(".metric.temp")));
      assert(!$(".metric.rh .valor"), "la humedad toma la del segundo Clima: " + r2Texto($(".metric.rh")));
    }, "estado", {devices: p13Dos});
  });
