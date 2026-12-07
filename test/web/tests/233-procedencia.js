  // El próximo riego dice de qué programa sale cuando hay programas por fase. Lo decide el
  // master (irrigation.program_source); sin programas por fase todo es el general y no se dice.
  await test("riego: el próximo riego dice si sale del programa de la fase o del general por falta de uno propio", () => conRiego(async (fx) => {
    const base = {...fx.data.state.irrigation, running: false, queue: [], test: null, confirmed: true, today: [], next: [{zone: 1, at: "12:00", s: 30, ml: null}]};
    const casos = [["phase", "Próximo riego: zona 1 a las 12:00 · 30 s · programa de la fase"],
      ["general_fallback", "Próximo riego: zona 1 a las 12:00 · 30 s · programa general: la fase no tiene uno propio"], ["general", "Próximo riego: zona 1 a las 12:00 · 30 s"]];
    for (const [origen, esperado] of casos) {
      fx.data.state.irrigation = {...base, program_source: origen};
      await abrir("estado", true);
      const linea = await until(() => [...document.querySelectorAll(".irrigation p")].find((p) => p.textContent.startsWith("Próximo riego")), "el próximo riego");
      const texto = linea.textContent.replace(/ /g, " ");
      assert(texto === esperado, origen + ": " + texto);
    }
  }));
