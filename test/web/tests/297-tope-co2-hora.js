  // «Tope de CO₂ por hora»: el aviso del master se traduce entero.
  await test("el aviso del tope de CO₂ por hora tiene traducción entera", async () => {
    for (const [texto, esperado] of [
      ["Tope de CO₂ por hora alcanzado (300 s)", "Hourly CO₂ cap reached (300 s)"],
      ["Hay saldo de CO₂ por hora de nuevo", "There is hourly CO₂ allowance again"]]) {
      const t = TRADUCCIONES_AVISOS.find(({re}) => re.test(texto));
      assert(t && texto.replace(t.re, t.en) === esperado, "sin traducción: " + texto + " → " + (t ? texto.replace(t.re, t.en) : "nada"));
    }
  });
