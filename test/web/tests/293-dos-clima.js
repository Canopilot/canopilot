  // Con dos Clima representa la sala el primero, con un aviso que dice cuál; sin mezclas
  // todavía: si al primero le falta la humedad, la tarjeta queda sin dato en vez de tomar la del segundo.
  const r2Texto = (el) => (el?.innerText || el?.textContent || "").replace(/\s+/g, " ").trim();

  await test("con dos Clima Estado dice que representa la sala el primero y dónde está el otro", async () => {
    await conEstado((fx) => { fx.sensors = p13Sensores(); fx.controllers = []; }, async () => {
      const aviso = await until(() => $("[data-punto-sala]"), "el aviso de qué Clima representa la sala");
      assert(aviso.dataset.puntoSala === "clima-a/sht3x_44", "representa la sala otro punto: " + aviso.dataset.puntoSala);
      assert(/primero/.test(r2Texto(aviso)) && /entrada/i.test(r2Texto(aviso)) && /Más mediciones/.test(r2Texto(aviso)),
        "el aviso no dice cuál ni dónde quedó el otro: " + r2Texto(aviso));
      assert(/canopia/i.test(r2Texto($(".point-head strong"))), "la cabecera no nombra al primero: " + r2Texto($(".point-head")));
    }, "estado", {devices: p13Dos});
    await conEstado((fx) => { fx.sensors = p13Sensores().slice(0, 2); fx.controllers = []; }, async () => {
      await until(() => $(".metric"), "las mediciones");
      assert(!$("[data-punto-sala]"), "con un solo Clima avisa igual");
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
