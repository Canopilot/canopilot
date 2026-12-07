await test("Equipos vacío dice una sola vez cómo agregarlo por IP", async () => {
  await conEstado(() => {}, async () => {
    const n = $("#app").textContent.split("por IP").length - 1;
    assert(n === 1, "«por IP» aparece " + n + " veces");
  }, "dispositivos", {devices: {devices: []}});
});
