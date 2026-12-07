await test("bloqueo CO2: traduce motivos conocidos en el aviso y el título", () => {
  const casos = [
    ["sin lectura de CO2", "no CO2 reading"],
    ["sin sensor de CO2", "no CO2 sensor"],
    ["CO2 en el tope de 2000 ppm", "CO2 at the limit of 2000 ppm"],
  ];
  const textoLibre = "Revisar con el instalador: lectura pendiente";
  for (const [motivo, ingles] of [...casos, [textoLibre, textoLibre]]) {
    const key = "nodo/co2";
    const estado = {
      outputs: [{key, on: false, observed: false, manual: false, owner: "base", cause: ""}],
      co2_guard: {reading_block: motivo},
    };
    const equipos = [{links: [{key, role: "co2_valvula"}]}];
    const salida = salidasConRoles(estado, equipos).outputs[0];
    const esperado = IDIOMA === "en" ? ingles : motivo;
    const panel = manualControls(salida, async () => {}, []);
    const aviso = $(".co2-sin-manual", panel);
    const botonOn = $$("button", panel).find((b) => b.dataset.modo === "ON");

    assert(salida.gasBloqueo === esperado, "motivo inesperado: " + salida.gasBloqueo);
    assert(aviso?.textContent === L("Prender deshabilitado: ", "Turn on disabled: ") + esperado + ".",
      "aviso inesperado: " + aviso?.textContent);
    assert(botonOn?.title === esperado, "título inesperado: " + botonOn?.title);
  }
});
