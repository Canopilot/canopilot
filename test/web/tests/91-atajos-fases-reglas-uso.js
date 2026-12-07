await test("atajos: Estoy en el cuarto muestra el cartel antes de lanzar, con minutos y qué toca", () => conAtajos(async (ctx) => {
  await abrir("estado");
  const antes = ctx.posts.length;
  await clic($('[data-shortcut="presencia"]'));
  const cartel = $("[data-atajo-alcance]");
  assert(cartel && !cartel.hidden, "Estoy en el cuarto lanzó sin cartel");
  assert(ctx.posts.length === antes, "lanzó antes de confirmar");
  assert(/15\s?min/.test(cartel.textContent) && /CO₂/.test(cartel.textContent), "el cartel no dice minutos ni qué toca: " + cartel.textContent.slice(0, 200));
  await clic($("[data-atajo-lanzar]", cartel));
  await until(() => ctx.posts.length > antes, "lanzar tras confirmar");
  assert(ctx.posts.at(-1).body?.id === "presencia", "lanzó otro atajo");
}));

await test("atajos: el cartel de Fumigar no imprime null y explica cada acción", () => conAtajos(async () => {
  await abrir("estado");
  await clic($('[data-shortcut="fumigar"]'));
  const cartel = $("[data-atajo-alcance]");
  assert(cartel && !cartel.hidden, "Fumigar no mostró el cartel");
  // Sin \b: el «null» va pegado al <p> siguiente («FumigarnullActúan»), y el límite de palabra no lo vería.
  assert(!/null/.test(cartel.textContent), "el cartel imprime null: " + cartel.textContent);
  const lineas = $$("[data-alcance-accion]", cartel);
  assert(lineas.length === 3, "falta una línea por acción que actúa: " + lineas.length);
  assert(lineas.every((l) => /^[^:]+: .{12,}/.test(l.textContent.trim())), "una acción no dice para qué: " + lineas.map((l) => l.textContent).join(" | "));
}, {devices: [{id: "atajo", driver: "esphome", links: ["co2_valvula", "extractor", "luz"].map((role) => ({key: "atajo/" + role, role, entity: (role === "luz" ? "light/" : "switch/") + role}))}]}));

await test("reglas: una regla incompleta no muestra «Activa» al lado de la casilla", async () => {
  const f0 = window.fetch;
  const regla = {id: "incompleta", name: "Fuga de luz", enabled: true, when: {kind: "sensor", key: "fantasma/lux", compare: "above", value: 1000, sustain_min: 0}, if: [], do: [{kind: "notify", text: "ok"}]};
  window.fetch = (u, o) => String(u).endsWith("/cp/api/rules") && !o?.method
    ? Promise.resolve(new Response(JSON.stringify({rules: [regla]}), {status: 200, headers: {"Content-Type": "application/json"}}))
    : f0(u, o);
  try {
    await abrir("reglas");
    const card = $('[data-regla="incompleta"]');
    assert(card, "no apareció la regla incompleta");
    const etiquetas = $$("label.chk", card).map((l) => l.textContent.trim());
    assert(!etiquetas.includes("Activa"), "la regla incompleta dice Activa: " + etiquetas.join(" | "));
    const casilla = $("input", $$("label.chk", card)[0]);
    assert(casilla && !casilla.checked && casilla.disabled, "la casilla de una regla incompleta quedó activable");
    assert(/Pendiente: /.test(card.innerText), "falta el Pendiente");
  } finally { window.fetch = f0; }
});

await test("fases: Activar muestra horario, objetivos y riegos antes de aplicar", () => conActivar(async (enviados) => {
  await abrir("fases");
  const activar = $$("#app button").find((b) => b.textContent === "Activar" && !b.disabled);
  assert(activar, "no hay una fase para activar");
  const card = activar.closest("details.fase");
  await clic($(":scope > summary", card));
  await clic(activar);
  assert(enviados.length === 0, "Activar aplicó la fase sin mostrar el efecto");
  const resumen = $("[data-activar-resumen]", card);
  assert(resumen && visible(resumen), "no mostró el resumen antes de aplicar");
  const texto = resumen.textContent;
  assert(/[Hh]orario|[Ll]uz/.test(texto) && /[Oo]bjetivo|[Tt]emp|VPD|HR/.test(texto) && /[Rr]iego/.test(texto), "el resumen no dice horario, objetivos y riegos: " + texto.slice(0, 240));
  await clic($("[data-activar-confirmar]", resumen));
  await until(() => enviados.length === 1 || visible($("[data-ciclo-confirmar]", card)), "confirmar no aplicó ni preguntó");
  if (enviados.length === 0) await clic($$("button", card).find((b) => b.textContent === "Mismo ciclo"));
  await until(() => enviados.length === 1, "confirmar no mandó phases/activate");
  assert(typeof enviados[0].name === "string", "el activate no lleva la fase");
}));
