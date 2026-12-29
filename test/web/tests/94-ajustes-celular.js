// Descargar, aviso de clave de fábrica a 390 px, contador de la nota, cabecera al renombrar, contraseña que confirma y dice dónde falla, y Ajustes a la vista en «Más».
await test("ajustes: el enlace de la copia en restaurar dice Descargar", async () => {
  await abrir("ajustes");
  const detalles = $("details.restaurar-respaldo");
  detalles.open = true;
  const entrada = $("input[type=file]", detalles);
  const datos = new DataTransfer();
  datos.items.add(new File([JSON.stringify({format: "canopilot-config", version: 1, config: {room: {id: "sala-94"}}})], "sala-94.json", {type: "application/json"}));
  entrada.files = datos.files;
  entrada.dispatchEvent(new Event("change"));
  const enlace = await until(() => $('a[download="canopilot-config.json"]'), "el resumen del respaldo con el enlace de la copia");
  assert(enlace.textContent.trim() === "Descargar…", "el enlace de la copia dice «" + enlace.textContent.trim() + "»");
});

await test("aviso de clave de fábrica: icono de alerta y sin cortarse a 390 px", async () => {
  await conEstado((s) => { s.factory_password = true; }, async () => {
    const aviso = $("#clave-fabrica");
    assert(aviso && visible(aviso), "no se ve el aviso de clave de fábrica");
    assert($("svg.icon", aviso), "al aviso le falta el icono de alerta");
    const caja = aviso.getBoundingClientRect(), enlace = $("a", aviso).getBoundingClientRect();
    assert(caja.left >= 0 && caja.right <= innerWidth, "el aviso se sale de la pantalla de " + innerWidth + " px");
    assert(enlace.right <= caja.right + 0.5 && enlace.left >= caja.left - 0.5, "el enlace «Cambiarla» se corta en el aviso");
    assert(aviso.scrollWidth <= aviso.clientWidth + 1, "el texto del aviso se corta");
  }, "estado");
});

await test("notas: el contador arranca en 0/512", async () => {
  await conEstado(() => {}, async () => {
    const cuenta = $(".notas-cuenta");
    assert(cuenta, "falta el contador de la nota");
    // Notas va plegada al final de Estado: el contador se ve al abrirla.
    const plegable = cuenta.closest("details"); if (plegable) plegable.open = true;
    assert(visible(cuenta), "el contador de la nota no se ve al abrir Notas");
    assert(cuenta.textContent === "0/512", "el contador dice «" + (cuenta ? cuenta.textContent : "nada") + "» al arrancar");
  }, "estado");
});

await test("ajustes: renombrar la sala refresca la cabecera", async () => {
  await abrir("ajustes");
  const fetchPrevio = window.fetch;
  window.fetch = (u, o) => o?.method === "POST" && String(u).endsWith("/cp/api/room")
    ? Promise.resolve(new Response(JSON.stringify({ok: true}), {status: 200, headers: {"Content-Type": "application/json"}}))
    : fetchPrevio(u, o);
  try {
    await escribir(campo($("#app"), "Nombre"), "Sala Prueba 94");
    await clic($$("button", $(".barra-guardar")).find((b) => b.textContent === "Guardar cambios"));
    await until(() => $("#titulo").textContent === "Sala Prueba 94", "la cabecera no cambió tras renombrar la sala");
  } finally { window.fetch = fetchPrevio; }
});

await test("ajustes: contraseña corta: el error sale con «Ir al campo» y dice el mínimo", async () => {
  await abrir("ajustes");
  const activar = $('#app input[data-campo="web_password_enabled"]');
  if (!activar.checked) await clic(activar);
  await escribir($('#app input[data-campo="web_password"]'), "123");
  await escribir($('#app input[data-campo="web_password_repite"]'), "123");
  await clic($$("button", $(".barra-guardar")).find((b) => b.textContent === "Guardar cambios"));
  await until(() => $(".error-guardar"), "no aparece el error de la contraseña");
  const caja = $(".error-guardar");
  assert(caja.textContent.includes("4 caracteres"), "el error no dice el mínimo: «" + caja.textContent + "»");
  assert($$("button", caja).some((b) => b.textContent === "Ir al campo"), "el error no ofrece «Ir al campo»");
});

await test("ajustes: cambiar la contraseña confirma que el navegador la va a pedir", async () => {
  await abrir("ajustes");
  const activar = $('#app input[data-campo="web_password_enabled"]');
  if (!activar.checked) await clic(activar);
  await escribir($('#app input[data-campo="web_password"]'), "clave94");
  await escribir($('#app input[data-campo="web_password_repite"]'), "clave94");
  const fetchPrevio = window.fetch;
  window.fetch = (u, o) => o?.method === "POST" && String(u).endsWith("/cp/api/settings")
    ? Promise.resolve(new Response(JSON.stringify({ok: true}), {status: 200, headers: {"Content-Type": "application/json"}}))
    : fetchPrevio(u, o);
  try {
    await clic($$("button", $(".barra-guardar")).find((b) => b.textContent === "Guardar cambios"));
    await until(() => $$(".toast").some((t) => t.textContent.includes("Listo. El navegador te va a pedir la clave nueva")), "no confirma el cambio de contraseña");
    assert($$(".toast").some((t) => t.textContent.includes("El navegador te va a pedir la clave nueva")), "el toast no avisa que el navegador la va a pedir");
  } finally { window.fetch = fetchPrevio; }
});

await test("390 px: el nombre de la sala entra en la cabecera", async () => {
  await conEstado((s) => { s.room = "Sala de floración y secado norte"; }, async () => {
    const t = $("#titulo"), barra = $(".topbar");
    assert(t.textContent === "Sala de floración y secado norte", "la cabecera no refrescó el nombre de la sala");
    const medir = (e) => Math.round(e.getBoundingClientRect().width);
    // sistema.css corta la marca con «…» a propósito; lo que pide es lugar reservado para la sala.
    assert(t.scrollWidth <= t.clientWidth + 1 || t.clientWidth >= 140, "no queda lugar para el nombre de la sala: texto " + t.scrollWidth + " px en caja de " + t.clientWidth + " px; topbar " + barra.clientWidth + ", brand " + medir($(".brand")) + ", brand-text " + medir($(".brand-text")) + ", top-tools " + medir($(".top-tools")) + ", titulo " + medir(t));
    assert(barra.scrollWidth <= barra.clientWidth + 1, "la cabecera se desborda: " + barra.scrollWidth + " px en " + barra.clientWidth + " px");
    const r = t.getBoundingClientRect();
    assert(r.left >= 0 && r.right <= innerWidth, "el nombre de la sala se sale de la pantalla");
  }, "estado");
});

await test("390 px: Ajustes se ve y se toca en «Más» sin scroll", async () => {
  await abrir("estado");
  await clic($("#menu"));
  const ajustes = $$("#nav a").find((a) => a.textContent.trim() === "Ajustes");
  assert(ajustes, "no hay enlace Ajustes en «Más»");
  const r = ajustes.getBoundingClientRect();
  assert(visible(ajustes) && r.bottom <= innerHeight, "Ajustes no se ve en «Más» sin scroll: top " + Math.round(r.top) + ", bottom " + Math.round(r.bottom) + ", alto " + innerHeight);
  const tope = document.elementFromPoint(r.left + r.width / 2, r.top + r.height / 2);
  assert(tope && ajustes.contains(tope), "algo tapa Ajustes en «Más»: " + (tope ? tope.tagName + "." + tope.className : "nada"));
  await clic($("#menu"));
});
