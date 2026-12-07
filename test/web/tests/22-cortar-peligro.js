await test("luces: Cortar tiene el estilo de una acción de riesgo", async () => {
  await abrir("luces");
  const b = await until(() => $("[data-cortar]"), "el botón Cortar");
  assert(b.classList.contains("danger"), "clases: " + b.className);
});
