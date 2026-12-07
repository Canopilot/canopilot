// Clave nueva con repetición, banner de fábrica; Alimentación de Luces y Gráficos con salidas retiradas marcadas,
// y paneles de acción apilados bajo 600 px. Sólo helpers de 00-comun.js.
// Los POST de settings van interceptados: ninguna clave llega al master real.
await test("ajustes acceso: clave nueva con repetición, no manda si no coinciden y avisa al guardar", async () => {
  const f0 = window.fetch, enviados = [];
  const claves = () => enviados.filter((b) => "web_password" in b);
  window.fetch = (u, o) => String(u).endsWith("/cp/api/settings") && o?.method === "POST"
    // La respuesta llega tarde, como por la red: el repintado del clic corre antes, no después de vaciar los campos.
    ? (enviados.push(JSON.parse(o.body)), new Promise((ok) => setTimeout(() => ok(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}})), 50)))
    : f0(u, o);
  const guardar = async () => clic(await until(() => $$("button").find((b) => b.textContent.trim() === "Guardar cambios"), "el botón Guardar cambios"));
  try {
    await abrir("ajustes");
    const seccion = await until(() => $('[data-seccion-ajustes="acceso"]'), "la sección Acceso de Ajustes");
    // Con la protección apagada los campos de clave están ocultos: se prende en el test, como lo haría el usuario.
    const activo = await until(() => $('[data-campo="web_password_enabled"]', seccion), "el interruptor de la clave web");
    if (!activo.checked) await clic(activo);
    const pass = await until(() => $('[data-campo="web_password"]', seccion), "el campo de clave nueva");
    const repite = await until(() => $('[data-campo="web_password_repite"]', seccion), "el campo de repetir la clave nueva");
    assert(pass.value === "", "la clave nueva no arranca vacía");
    assert(repite.value === "", "el campo de repetir no arranca vacío");
    await escribir(pass, "clave-nueva-1");
    await escribir(repite, "clave-nueva-2");
    await guardar();
    await until(() => seccion.textContent.includes("tienen que ser iguales"), "el aviso de claves distintas");
    assert(claves().length === 0, "mandó settings con claves distintas: " + JSON.stringify(claves()));
    await escribir(repite, "clave-nueva-1");
    await guardar();
    const guardado = await until(() => claves()[0], "el POST de settings con la clave nueva");
    assert(guardado.web_password === "clave-nueva-1", "la clave que se manda no es la nueva");
    await until(() => $$(".toast").some((t) => t.textContent.includes("Listo. El navegador te va a pedir la clave nueva")), "el aviso de clave guardada");
    assert(pass.value === "" && repite.value === "", "los campos de clave no quedaron vacíos tras guardar");
    assert($("#clave-fabrica").hidden, "el banner de clave de fábrica sigue visible tras guardar");
    // Visto en la VM: los campos se vaciaban después de repintar el aviso y Acceso seguía con «Cambios sin guardar».
    assert($$(".sin-guardar", seccion).every((a) => a.hidden), "Acceso sigue con «Cambios sin guardar» tras guardar la clave");
  } finally { window.fetch = f0; }
});

// Con la protección apagada el campo de la clave está oculto y no puede tomar el foco: el caso del banner es con la protección prendida.
await test("ajustes: Cambiarla del banner de fábrica abre Acceso y pone el foco en la clave nueva", async () => {
  const f0 = window.fetch, ajustes = await get("settings");
  window.fetch = (u, o) => String(u).endsWith("/cp/api/settings") && !o?.method
    ? Promise.resolve(new Response(JSON.stringify({...ajustes, web_password_enabled: true}), {status: 200, headers: {"Content-Type": "application/json"}}))
    : f0(u, o);
  try {
    await conEstado((fx) => { fx.factory_password = true; }, async () => {
      const link = await until(() => { const a = $("#clave-fabrica a"); return a && visible($("#clave-fabrica")) ? a : null; }, "el banner de clave de fábrica");
      await clic(link);
      await until(() => { const p = $('[data-seccion-ajustes="acceso"] [data-campo="web_password"]'); return p && document.activeElement === p ? p : null; }, "el foco en la clave nueva tras Cambiarla", 8000);
    }, "ajustes");
  } finally { window.fetch = f0; }
});

const equipoConSalidas = (links) => ({devices: [{id: "luz", kind: "luz", driver: "esphome", host: "192.0.2.5", status: "ok", links}]});
const salida85 = (key, role, extra = {}) => ({key, entity: "switch/" + key.split("/")[1], role, present: true, ...extra});

await test("luces alimentación: no ofrece bomba, humidificador ni salidas «No la uso»", () => conEstado(() => {}, async () => {
  const sel = await until(() => $("select[data-alimentacion]"), "el selector de alimentación de la luz");
  const valores = [...sel.options].map((o) => o.value);
  for (const k of ["riego/bomba", "sala/humi", "sala/vieja"]) assert(!valores.includes(k), "la alimentación ofrece " + k + ": " + valores.join(", "));
  assert(valores.includes("sala/luz"), "la alimentación no ofrece la salida de luz: " + valores.join(", "));
}, "luces", {devices: equipoConSalidas([
  salida85("sala/luz", ""),
  salida85("riego/bomba", "bomba"),
  salida85("sala/humi", "humidificador"),
  salida85("sala/vieja", "", {no_use: true}),
])}));

await test("gráficos: una salida «No la uso» se marca retirada en los eventos", () => conEstado((fx) => {
  fx.outputs = [...(fx.outputs || []), {key: "sala/vieja"}];
}, async () => {
  const chip = await until(() => $('#app button.chip-u[data-evento="sala/vieja"]'), "el chip de la salida retirada");
  assert(chip.textContent.includes("retirada"), "el chip no dice retirada: " + chip.textContent.trim());
}, "graficos", {devices: equipoConSalidas([
  salida85("sala/luz", ""),
  salida85("sala/vieja", "", {no_use: true}),
])}));

await test("paneles de acción: bajo 600 px el texto va arriba y los botones quedan dentro del borde", async () => {
  await abrir("estado", true);
  const aviso = document.createElement("div");
  aviso.className = "notice warning corte-panel";
  aviso.innerHTML = '<span>Cortar la alimentación del riego</span><div class="acciones"><button class="danger">Cortar</button><button class="ghost">Cancelar</button></div>';
  $("#app").appendChild(aviso);
  try {
    // La regla vive en un @media (max-width:599px): se mira en la hoja, así la prueba no depende del ancho del runner.
    const apila = [...document.styleSheets].some((hoja) => [...hoja.cssRules].some((r) =>
      r.media && /max-width:\s*599px/.test(r.media.mediaText) &&
      [...r.cssRules].some((c) => /corte-panel/.test(c.selectorText || "") && c.style.flexDirection === "column")));
    assert(apila, "no hay regla que apile .corte-panel bajo 600 px");
    if (innerWidth < 600) assert(getComputedStyle(aviso).flexDirection === "column", "el panel no apila a " + innerWidth + " px");
    const sale = $$("button", aviso).some((b) => b.getBoundingClientRect().right > innerWidth + 0.5);
    assert(!sale, "algún botón sale del borde a " + innerWidth + " px");
  } finally { aviso.remove(); }
});
