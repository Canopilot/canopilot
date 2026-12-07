// Pulido de uso a 390 px.
// Predicción con el código viejo: 1 pasa (el padding ya existía), 2, 5 y 8 fallan; 4 a medir.
// El alta marcada sucia por tocar el tipo se arregla al integrar el carril del alta.

const bajoBarra = (barra, raiz) => {
  const b = barra.getBoundingClientRect();
  return $$(raiz + " *").filter((el) => el.children.length === 0 && el.textContent.trim() && !el.closest(".topbar, .nav-bottom, .barra-guardar, .toast"))
    .filter((el) => {
      const r = el.getBoundingClientRect();
      return r.height > 0 && r.bottom > b.top && r.top < b.bottom && r.right > b.left && r.left < b.right;
    })
    .map((el) => el.textContent.trim().slice(0, 40));
};

await test("en 390 px, al final del scroll de Estado nada queda bajo la barra inferior", async () => {
  await abrir("estado");
  const barra = await until(() => $(".nav-bottom"), "la barra inferior");
  window.scrollTo(0, document.body.scrollHeight);
  await sleep(150);
  const abajo = bajoBarra(barra, "#app main");
  window.scrollTo(0, 0);
  assert(abajo.length === 0, "bajo la barra al final del scroll: " + abajo.join(" | "));
});

await test("el globo del toast no tapa datos de Estado en 390 px", async () => {
  await abrir("estado");
  $$(".toast").forEach((t) => t.remove());
  toast("Guardado");
  const globo = await until(() => $(".toast"), "el globo");
  const g = globo.getBoundingClientRect();
  const tapados = $$("#app main *").filter((el) => el.children.length === 0 && el.textContent.trim() && !el.closest(".topbar, .toast"))
    .filter((el) => {
      const r = el.getBoundingClientRect();
      return r.height > 0 && r.bottom > g.top && r.top < g.bottom && r.right > g.left && r.left < g.right;
    }).map((el) => el.textContent.trim().slice(0, 40));
  $$(".toast").forEach((t) => t.remove());
  assert(tapados.length === 0, "el globo tapa: " + tapados.join(" | "));
});

await test("en 358 px el botón de prueba de Riego más largo queda dentro de su tarjeta", async () => {
  await abrir("estado");
  const marco = h("div", {class: "card", style: "width:358px;box-sizing:border-box"},
    h("div", {class: "prueba"}, h("div", {class: "acciones"}, h("label", {}, "Segundos", h("input", {type: "number", value: "10"})),
      h("button", {type: "button"}, "Probar bomba sin válvula"))));
  $("#app").append(marco);
  try {
    const c = marco.getBoundingClientRect(), b = marco.querySelector("button").getBoundingClientRect();
    assert(b.right <= c.right + 0.5 && b.left >= c.left - 0.5, "el botón se sale: " + Math.round(b.right) + " > " + Math.round(c.right));
  } finally { marco.remove(); }
});

await test("con la nota vacía, Estado muestra el contador en 0/512", async () => {
  await abrir("estado");
  const nota = await until(() => $('#app textarea[aria-label="Nota"]'), "el cuadro de nota");
  nota.value = "";
  nota.dispatchEvent(new Event("input", {bubbles: true}));
  await sleep(50);
  const cuenta = $("#app .notas-cuenta");
  assert(cuenta && !cuenta.hidden && cuenta.textContent.trim() === "0/512", "con la nota vacía el contador debe decir 0/512: " + (cuenta && cuenta.textContent));
  nota.value = "abc";
  nota.dispatchEvent(new Event("input", {bubbles: true}));
  await sleep(50);
  const con = $("#app .notas-cuenta");
  assert(con && !con.hidden && con.textContent.trim() === "3/512", "con texto el contador debe decir 3/512: " + (con && con.textContent));
  nota.value = "";
  nota.dispatchEvent(new Event("input", {bubbles: true}));
});

await test("el banner de contraseña de fábrica ocupa una sola línea en 390 px", async () => {
  await abrir("estado");
  pintarClaveFabrica(true);
  const el = await until(() => { const e = $("#clave-fabrica"); return e && !e.hidden ? e : null; }, "el banner");
  const lh = parseFloat(getComputedStyle(el).lineHeight) || parseFloat(getComputedStyle(el).fontSize) * 1.4;
  const cs = getComputedStyle(el);
  const alto = el.getBoundingClientRect().height - ["paddingTop", "paddingBottom", "borderTopWidth", "borderBottomWidth"].reduce((s, k) => s + parseFloat(cs[k]), 0);
  const texto = el.textContent;
  const enlace = el.querySelector('a[href="#ajustes"]');
  pintarClaveFabrica(false);
  assert(alto <= lh * 1.6, "el banner ocupa " + Math.round(alto) + " px (una línea ≈ " + Math.round(lh) + " px)");
  assert(texto.includes("contraseña de fábrica") && !texto.includes("canopilot"), "cambió el texto: " + texto);
  assert(enlace && enlace.textContent === "Cambiarla", "se perdió el enlace a Ajustes");
});
