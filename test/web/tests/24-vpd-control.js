await test("estado: el VPD muestra la lectura cruda del control (reading), no el promedio, y sin línea extra", async () => {
  await conEstado((s) => {
    const sensor = (s.sensors || []).find((x) => x.key === "clima/vpd") || {key: "clima/vpd", value: 0.8, age_s: 12};
    if (!(s.sensors || []).some((x) => x.key === "clima/vpd")) s.sensors = [...(s.sensors || []), sensor];
    sensor.value = 0.8; sensor.age_s = 12;
    s.controllers = [...(s.controllers || []).filter((c) => c.variable !== "vpd"), {id: "vpd-ctrl", variable: "vpd", value: 1.2, reading: 0.9, target: 1.1, why: "in_band", members: {used: 1, expected: 1}}];
  }, async () => {
    const big = await until(() => $(".metric.vpd .big"), "la métrica de VPD");
    assert(big.textContent.includes("0,9"), "el número grande no es la lectura cruda del control: " + big.textContent);
    assert(!big.textContent.includes("1,2"), "el número grande muestra el promedio del mando: " + big.textContent);
    assert(!$("[data-lectura-sensor]"), "volvió la línea con la lectura de un sensor");
  });
});
