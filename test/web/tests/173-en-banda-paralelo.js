// En banda hoy: la franja sin datos deja su hueco, así el sol de una tarjeta queda a la altura del sol de la vecina.

await test("estado: «En objetivo hoy» lista cada variable con sus franjas y omite la noche sin total", async () => {
  await conEstado((fx) => {
    fx.phase = "prueba"; fx.light.state = "on";
    fx.sensors = [{key: "clima/temp", value: 25, age_s: 2}, {key: "clima/rh", value: 60, age_s: 2}];
    fx.controllers = [{id: "t", variable: "temp", value: 25, target: 25, why: "in_band", active: true},
      {id: "hr", variable: "rh", value: 60, target: 60, why: "in_band", active: true}];
  }, async () => {
    const card = await until(() => $(".objetivo-hoy[data-en-banda]"), "En objetivo hoy");
    // La tarjeta lista cada variable con sus franjas: sin columnas que alinear ni hueco de noche.
    const filas = (v) => $$(`.en-banda-fila[data-variable='${v}']`, card);
    assert(filas("temp").length === 1 && filas("temp")[0].dataset.franja === "day", "la temperatura sin noche no muestra sólo su franja de día: " + filas("temp").map((f) => f.dataset.franja).join());
    assert(filas("rh").length === 2 && filas("rh").some((f) => f.dataset.franja === "night"), "la humedad con día y noche no tiene sus dos franjas: " + filas("rh").length);
  }, "estado", {
    phases: {phases: [{name: "prueba", day: {temp: 25, rh: 60}, night: {temp: 22, rh: 60}}]},
    controllers: {controllers: [
      {id: "t", variable: "temp", enabled: true, targets: [{phase: "prueba", day: 25, night: 22}], today: {day_in: 300, day_total: 600, night_in: 0, night_total: 0}},
      {id: "hr", variable: "rh", enabled: true, targets: [{phase: "prueba", day: 60, night: 60}], today: {day_in: 300, day_total: 600, night_in: 500, night_total: 600}}]}
  });
});
