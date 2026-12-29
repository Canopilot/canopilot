// «Poner objetivo» de CO₂ abre el ambiente en CO₂ y marca las fases sin objetivo de día; Aire dice el estado del equipo, un solo objetivo, y por qué pide esa consigna.
await test("CO₂ estado: «Poner objetivo» abre el ambiente con CO₂ elegido y marca las fases sin objetivo de día", () => conEstado((fx) => { sinCo2(fx); fx.sensors.push({key: "gas/co2", value: 901.6, age_s: 2}); }, async () => {
  try {
    const m = $(".metric.co2");
    const enlace = m && $$("a", m).find((a) => /Poner objetivo/.test(a.textContent));
    assert(enlace, "Sólo lectura no ofrece «Poner objetivo»: " + (m && m.innerText));
    await clic(enlace);
    await until(() => $$("#app select").find((s) => s.value === "co2"), "el ambiente con CO₂ elegido");
    // El bloque de CO₂ vive dentro de «Avanzado», cerrado de fábrica: se abre como lo haría una persona.
    await until(() => { const c = $(".co2-avanzado"); const av = c?.closest("details.avanzado"); if (av) av.open = true; return c && visible(c) ? c : null; }, "el bloque de CO₂ del ambiente");
    const filas = $$(".targets-fila:not(.targets-cab)");
    assert(filas.length > 0, "no hay filas de objetivo por fase");
    for (const fila of filas) {
      const falta = $$(".mute", fila).find((s) => /Falta/.test(s.textContent));
      const dia = $("input", fila);
      assert(falta && dia, "fila sin marcador «Falta»: " + fila.innerText);
      assert(visible(falta) === (dia.value.trim() === ""), "«Falta» no coincide con el objetivo de día: " + fila.innerText);
    }
    assert(filas.some((f) => visible($$(".mute", f).find((s) => /Falta/.test(s.textContent)))), "ninguna fase marcada como que falta");
    assert(pedirAmbienteCo2 === false, "la bandera de «Poner objetivo» quedó prendida");
  } finally { pedirAmbienteCo2 = false; }
}, "estado", {controllers: {controllers: []}}));

await test("Aire: sin salida, el rótulo dice «Le pediría» y la nota «sin enviar», un solo objetivo, y no explica ni dice estado", () => conEstado((fx) => {
  Object.assign(fx.aire, {output: null, idle: "", emergency: false, why: "fija"});
}, async () => {
  const rotulo = await until(() => $("[data-aire-consigna-rotulo]"), "el rótulo de la consigna");
  assert(rotulo.textContent.trim() === "temperatura calculada" && $("[data-aire-consigna-nota]")?.textContent.trim() === "sin enviar", "rótulo incorrecto: " + rotulo.textContent + " / " + ($("[data-aire-consigna-nota]")?.textContent || "sin nota"));
  const metricas = $(".aire-metricas");
  assert(metricas && (metricas.textContent.match(/objetivo/g) || []).length === 1, "no hay un solo objetivo: " + (metricas && metricas.innerText));
  const porque = $("[data-aire-porque]"), estado = $("[data-aire-estado]");
  assert(porque && !visible(porque), "explica el porqué sin salida: " + (porque && porque.textContent));
  assert(!visible(estado), "dice el estado del equipo sin salida: " + (estado && estado.textContent));
}, "aire"));

await test("Aire: con consigna fija explica por qué la pide sin inferir el estado físico", () => conEstado((fx) => {
  Object.assign(fx.aire, {output: "potencia/aire", why: "fija", idle: "", emergency: false});
}, async () => {
  const porque = await until(() => { const p = $("[data-aire-porque]"); return p && visible(p) ? p : null; }, "la explicación de la consigna");
  assert(/sin tener en cuenta la sala/.test(porque.textContent), "la explicación no dice por qué: " + porque.textContent);
  assert(!$("[data-aire-estado]"), "la página infiere el estado del aire");
}, "aire"));

await test("Aire: cuando Cuidar el VPD retiene la consigna dice por qué", async () => {
  for (const [why, texto] of [["vpd_bajo", /VPD bajo.*no sube/], ["vpd_alto", /VPD alto.*no baja/]]) await conEstado((fx) => {
    Object.assign(fx.aire, {output: "potencia/aire", mode: "phase", why, idle: "", emergency: false});
  }, async () => {
    const porque = await until(() => { const p = $("[data-aire-porque]"); return p && visible(p) ? p : null; }, "la explicación de " + why);
    assert(texto.test(porque.textContent), "explicación de " + why + ": " + porque.textContent);
  }, "aire");
});

await test("Aire: Cuidar el VPD avisa cuando ningún ambiente regula el VPD", async () => {
  for (const [controllers, avisa] of [
    [[{id: "hr", variable: "rh", active: true}], true],
    [[{id: "v", variable: "vpd", active: false}], true],
    [[{id: "v", variable: "vpd", active: true}], false]
  ]) await conEstado((fx) => {
    Object.assign(fx.aire, {output: "potencia/aire", mode: "phase", idle: "", emergency: false});
    fx.controllers = controllers;
  }, async () => {
    const cuidar = await until(() => $("[data-campo=vpd_care]"), "la opción"), aviso = $("[data-aire-vpd-sin-control]");
    cuidar.closest("details").open = true;
    assert(!cuidar.checked && aviso && !visible(aviso), "avisa con la opción apagada");
    await clic(cuidar);
    assert(visible(aviso) === avisa, "aviso " + visible(aviso) + " con " + JSON.stringify(controllers));
  }, "aire");
});

await test("Aire: con el equipo sin respuesta no repite la explicación ni el estado", () => conEstado((fx) => {
  Object.assign(fx.aire, {output: "potencia/aire", why: "fija", idle: "sin_respuesta", emergency: false});
}, async () => {
  await until(() => $("[data-aire-motivo]"), "el motivo");
  const porque = $("[data-aire-porque]"), estado = $("[data-aire-estado]");
  assert(porque && !visible(porque), "explica el porqué con el equipo sin respuesta");
  assert(!visible(estado), "muestra el estado con el equipo sin respuesta");
}, "aire"));
