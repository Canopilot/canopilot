await test("estado: el nombre de la salida en el celular no se corta con puntos suspensivos", async () => {
  await abrir("estado", true);
  const nombre = await until(() => $(".salida>summary .nombre"), "un nombre de salida");
  const estilo = getComputedStyle(nombre);
  assert(estilo.whiteSpace !== "nowrap" && estilo.textOverflow !== "ellipsis", "el nombre sigue cortado: " + estilo.whiteSpace + " / " + estilo.textOverflow);
  assert(nombre.textContent.trim().length > 0, "el nombre está vacío");
});
