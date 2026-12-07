await test("el primer gráfico es temperatura y humedad del primer Clima, no sólo VPD", async () => {
  try { localStorage.clear(); } catch (e) { /* sin almacenamiento */ }
  if (window.graficosApp && graficosApp.sesion) graficosApp.sesion.seleccion = null;
  await conEstado((fx) => {
    fx.sensors = [
      {key: "clima1/temp", value: 24, age_s: 1},
      {key: "clima1/rh", value: 50, age_s: 1},
      {key: "clima1/vpd", value: 1.1, age_s: 1},
    ];
    fx.outputs = [];
  }, async () => {
    const on = $$("[data-senal][aria-pressed=true]").map((b) => b.dataset.senal);
    const puntos = [...new Set(on.map((k) => k.slice(0, k.lastIndexOf("/"))))];
    assert(puntos.length === 1 && (puntos[0] === "clima" || puntos[0].startsWith("clima")), "no abrió el primer Clima: " + on.join(","));
    assert(on.some((k) => k.endsWith("/temp")) && on.some((k) => k.endsWith("/rh")), "no abrió con temperatura y humedad: " + on.join(","));
    assert(!on.some((k) => k.endsWith("/vpd")), "abrió con VPD: " + on.join(","));
  }, "graficos");
});
