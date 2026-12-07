// Fases muestra el nivel de luces sólo con una salida dimmeable (mismo criterio que Luces), y Controladores
// alinea Objetivo con Banda total y pone Quitar ambiente y Cancelar en una misma fila. Usa dimmer() y getsLuces() de 10-luces.js.

await test("fase: el nivel de luces se ofrece sólo si hay una salida dimmeable", async () => {
  for (const devices of [[dimmer()], []]) {
    await conMock(getsLuces({devices}), async () => {
      await abrir("fases");
      const campo = await until(() => $("[data-nivel]"), "el campo Nivel de luces en Fases");
      const muestra = !campo.closest("[hidden]");
      assert(muestra === hayRegulable(devices), "con " + devices.length + " equipos muestra " + muestra + " y hayRegulable dice " + hayRegulable(devices));
    });
  }
});

await test("control: Objetivo y Banda total empiezan a la misma altura, y Quitar ambiente queda en el pie del editor", async () => {
  const [primero] = (await get("controllers")).controllers;
  await conEstado(() => {}, async () => {
    const card = control(primero.id);
    assert(card, "no está la tarjeta del controlador " + primero.id);
    const etiqueta = (re) => $$("label", card).find((l) => re.test(l.firstChild?.textContent || ""));
    const objetivo = etiqueta(/^Objetivo/)?.nextElementSibling, banda = etiqueta(/^Banda total/)?.nextElementSibling;
    assert(objetivo && banda, "faltan Objetivo o Banda total");
    const arriba = (el) => Math.round(el.getBoundingClientRect().top);
    assert(arriba(objetivo) === arriba(banda), "Objetivo y Banda total no empiezan a la misma altura: " + arriba(objetivo) + " vs " + arriba(banda));
    const acc = $(".acciones-ambiente", card);
    assert(acc, "faltan las acciones del ambiente");
    const quitar = $$("button", acc).find((b) => b.textContent === "Quitar ambiente");
    const cancelar = $$("button", acc).find((b) => b.textContent === "Cancelar");
    // Cancelar pertenece al alta, mientras que Quitar va al pie del editor del ambiente guardado.
    assert(quitar && !cancelar, "Quitar ambiente falta, o un ambiente guardado ofrece Cancelar");
    assert(acc.parentElement.lastElementChild === acc && quitar.classList.contains("chico"), "falta la acción compacta al pie");
  }, "controladores");
});
