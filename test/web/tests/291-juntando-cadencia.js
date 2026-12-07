  // /history publica la cadencia de guardado (sample_s) y el aviso «juntando» vuelve a decir «cada N min»
  // con ese dato, nunca con el balde de dibujo (bucket_s). Sin sample_s (master anterior) no da número.
  await test("con sample_s dice cada cuánto guarda el historial, sin tomar el balde de dibujo", () =>
    p13Graficos({mod: (fx) => { fx.sensors = p13Sensores(); }, historia: (j) => ({...p13Vacio(j), bucket_s: 1680, sample_s: 120})}, async () => {
      const causa = await p13Causa();
      assert(causa.dataset.historyEmpty === "juntando", "no dice que junta muestras: " + causa.dataset.historyEmpty);
      assert(/cada 2 min/.test(causa.textContent) && !/cada 28 min/.test(causa.textContent), "cadencia: " + causa.textContent);
    }));

  await test("el master publica sample_s y sin él la web no inventa la cadencia", async () => {
    const j = await get("history?hours=6&keys=clima-a/sht3x_44/temp").catch(() => null);
    assert(j && j.sample_s === 60, "el master no publica sample_s: " + JSON.stringify(j && {bucket_s: j.bucket_s, sample_s: j.sample_s}));
    await p13Graficos({mod: (fx) => { fx.sensors = p13Sensores(); }, historia: (h) => { const v = p13Vacio(h); delete v.sample_s; return v; }}, async () => {
      const causa = await p13Causa();
      assert(causa.dataset.historyEmpty === "juntando" && !/cada \d+ min/.test(causa.textContent), "sin sample_s: " + causa.textContent);
    });
  });
