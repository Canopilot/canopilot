await test("con cero equipos confirmados el punto no es verde y dice Sin equipos", async () => {
  await conEstado((fx) => {
    fx.devices = {total: 0, responding: 0, silent: [], pending: []};
  }, async () => {
    const el = $("#frescura");
    assert(el && !el.hidden, "la pastilla no está");
    assert(!el.classList.contains("bueno"), "sigue verde: " + el.className);
    assert(!el.classList.contains("solo-punto"), "el punto solo esconde el texto: " + el.className);
    assert(/Sin equipos/.test(el.textContent), "no dice Sin equipos: " + JSON.stringify(el.textContent));
    // Un «Guardado» en la cabecera esconde la pastilla un par de segundos: el texto queda cuando se va.
    await until(() => visible(el), "el texto no se ve");
  }, "estado");
});
