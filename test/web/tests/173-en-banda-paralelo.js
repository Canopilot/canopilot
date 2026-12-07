// En banda hoy: la franja sin datos deja su hueco, así el sol de una tarjeta queda a la altura del sol de la vecina.

await test("estado: «En banda hoy» alinea sol con sol aunque una tarjeta no tenga noche", async () => {
  await conEstado((fx) => {
    fx.phase = "prueba"; fx.light.state = "on";
    fx.sensors = [{key: "clima/temp", value: 25, age_s: 2}, {key: "clima/rh", value: 60, age_s: 2}];
    fx.controllers = [{id: "t", variable: "temp", value: 25, target: 25, why: "in_band", active: true},
      {id: "hr", variable: "rh", value: 60, target: 60, why: "in_band", active: true}];
  }, async () => {
    const temp = await until(() => $(".metric.temp [data-en-banda]"), "En banda de la temperatura");
    const rh = await until(() => $(".metric.rh [data-en-banda]"), "En banda de la humedad");
    assert($$(".en-banda-fila", temp).length === 1 && $$(".en-banda-hueco", temp).length === 1, "la temperatura sin noche no dejó el hueco de la noche");
    assert($$(".en-banda-fila", rh).length === 2 && !$(".en-banda-hueco", rh), "la humedad con día y noche no tiene que dejar hueco");
    assert(getComputedStyle($(".en-banda-hueco", temp)).visibility === "hidden", "el hueco se ve");
    // En una columna sola (pantalla angosta) no hay vecina con la que alinear.
    if (Math.abs(temp.getBoundingClientRect().left - rh.getBoundingClientRect().left) > 20) {
      // El pie va al fondo: el contenido de arriba (chip, «sigue al VPD», «Pausado») no lo corre.
      const fondo = (c) => c.closest(".metric").querySelector(".pie-banda").getBoundingClientRect().bottom;
      assert(Math.abs(fondo(temp) - fondo(rh)) <= 1, "los pies no terminan a la misma altura: " + fondo(temp) + " vs " + fondo(rh));
      const sol = (c) => $('.en-banda-fila[data-franja="day"]', c).getBoundingClientRect().top;
      assert(Math.abs(sol(temp) - sol(rh)) <= 2, "el sol de la temperatura no queda a la altura del de la humedad: " + sol(temp) + " vs " + sol(rh));
    }
  }, "estado", {
    phases: {phases: [{name: "prueba", day: {temp: 25, rh: 60}, night: {temp: 22, rh: 60}}]},
    controllers: {controllers: [
      {id: "t", variable: "temp", enabled: true, targets: [{phase: "prueba", day: 25, night: 22}], today: {day_in: 300, day_total: 600, night_in: 0, night_total: 0}},
      {id: "hr", variable: "rh", enabled: true, targets: [{phase: "prueba", day: 60, night: 60}], today: {day_in: 300, day_total: 600, night_in: 500, night_total: 600}}]}
  });
});
