await test("sin fecha de inicio se lee entero en el celular", async () => {
  await conEstado((fx) => {
    fx.phase = "vege";
    fx.phase_progress = {started_on: null};
  }, async () => {
    const el = [...$$(".phase-card *")].reverse().find((e) => e.children.length === 0 && /sin fecha de inicio/.test(e.textContent));
    assert(el, "no está el texto");
    let recortado = false;
    for (let n = el; n && n !== document.body; n = n.parentElement) {
      const s = getComputedStyle(n);
      if ((s.overflowX === "hidden" || s.overflow === "hidden") && n.scrollWidth > n.clientWidth + 1) recortado = true;
    }
    assert(!recortado, "«sin fecha de inicio» queda recortado");
  }, "estado");
});
