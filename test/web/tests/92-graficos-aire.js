// Gráficos abre en 24 h con temperatura, humedad y VPD, la nota de fase sólo aparece con momentos sin fase, y el aire sin equipo lo dice sin nombrar un nodo Aire.
const norma = (s) => s.replace(/ /g, " ");
const RANGOS_TXT = ["6 h", "24 h", "7 d"];
const notaFase = "Los ratos sin fase registrada quedan afuera.";
const dibujado = () => until(() => franjas().length > 0, "que dibuje el gráfico");

await test("Gráficos: abre en 24 h cuando no hay preferencia guardada", async () => {
  // Los tests de 08 dejan una preferencia guardada (última selección en 24 h): se aparta para medir el arranque limpio.
  const room = (await get("state")).room || "cuarto";
  const clave = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(room), previa = localStorage.getItem(clave);
  const horasPrevias = graficosApp.sesion.horas, seleccionPrevia = graficosApp.sesion.seleccion;
  localStorage.removeItem(clave); graficosApp.sesion.horas = graficosApp.utilidades.HORAS_INICIALES; graficosApp.sesion.seleccion = null;
  try {
    await conHistoria(completa, async (pedidos) => {
      await dibujado();
      const activo = $$("button", $("#app")).find((b) => RANGOS_TXT.includes(norma(b.textContent)) && b.getAttribute("aria-pressed") === "true");
      assert(activo && norma(activo.textContent) === "24 h", "abre en " + (activo ? norma(activo.textContent) : "ninguno"));
      assert(pedidos.some((p) => p.hours === 24), "no pidió 24 h: " + JSON.stringify(pedidos));
    }, "graficos", {}, {seleccionInicial: true});
  } finally {
    if (previa !== null) localStorage.setItem(clave, previa);
    graficosApp.sesion.horas = horasPrevias; graficosApp.sesion.seleccion = seleccionPrevia;
  }
});

await test("Gráficos: abre con temperatura, humedad y VPD del punto general cuando no hay elección guardada", () => conHistoria(completa, async () => {
  await until(() => franja("temp") && franja("rh") && franja("vpd"), "que dibuje temperatura, humedad y VPD");
  const vars = franjas().map((g) => g.dataset.variable).sort().join();
  assert(vars === "rh,temp,vpd" && elegido(chipSenal("clima/temp")) && elegido(chipSenal("clima/rh")) && elegido(chipSenal("clima/vpd")), "abrió con " + vars);
}, "graficos", {}, {seleccionInicial: true}));

await test("Gráficos: la nota de fase no aparece si no hay momentos sin fase", () => conHistoria(completa, async () => {
  await dibujado();
  assert(!$("#app").textContent.includes(notaFase), "la nota de fase aparece sin momentos sin fase");
}));

const conHuecos = (p) => ({body: {...completa(p).body, cycle_stats: {"clima/temp": {unknown: {n: 2, samples: 2}}}}});
await test("Gráficos: la nota de fase aparece cuando hay momentos sin fase", () => conHistoria(conHuecos, async () => {
  await dibujado();
  await until(() => $("#app").textContent.includes(notaFase), "la nota con momentos sin fase", 5000);
}));

await test("aire: sin equipo dice que no hay equipo de aire y manda a Equipos, sin nombrar un nodo Aire", () => conEstado((fx) => { fx.aire.equipment = null; }, async () => {
  // Sólo el estado del equipo (aire.js:17 y :228); la tarjeta «Ahora» (comun-base.js:465) también dice «nodo Aire» y no es de este boundary.
  const enlace = $$('#app a[href="#dispositivos"]').find((a) => a.parentElement?.getAttribute("role") === "status");
  assert(enlace, "falta el enlace a Equipos en el estado del equipo");
  const texto = enlace.parentElement.textContent;
  assert(texto.includes("No hay equipo de aire"), "falta la frase de equipo de aire: " + texto.slice(0, 160));
  assert(!texto.includes("nodo Aire"), "el estado del equipo todavía pide abrir un nodo Aire: " + texto.slice(0, 160));
}, "aire"));

await test("aire: el límite de alarma dice alarma, no aviso", () => conEstado(() => {}, async () => {
  const texto = $("#app").textContent;
  assert(texto.includes("Alarma si llega a"), "no está el campo de alarma");
  assert(texto.includes("se genera la alarma"), "el texto del límite no dice alarma");
  assert(!texto.includes("se genera el aviso"), "el límite sigue diciendo aviso");
}, "aire"));

await test("aire: el botón de acción de Buscar no repite el rótulo de la pestaña", () => conEstado(() => {}, async () => {
  await clic($("[data-aire-accion='camino-buscar']"));
  const accion = await until(() => $("[data-aire-accion='buscar']"), "el botón de acción de Buscar");
  assert(norma(accion.textContent) !== "Buscar", "el botón de acción repite «Buscar»: " + accion.textContent);
}, "aire"));

await test("aire en inglés: las citas van con «», no con comillas curvas", async () => {
  const html = await (await fetch("/cp/")).text();
  const idiomaPrevio = localStorage.getItem("cp-web:idioma");
  const fx = JSON.parse(JSON.stringify(await get("state")));
  fx.aire.equipment = null;
  const stub = () => {
    localStorage.setItem("cp-web:idioma", JSON.stringify("en"));
    const fetchReal = window.fetch.bind(window);
    window.fetch = (url, opts) => String(url).endsWith("/cp/api/state")
      ? Promise.resolve(new Response(JSON.stringify(window.__fx), {status: 200, headers: {"Content-Type": "application/json"}}))
      : fetchReal(url, opts);
  };
  const marco = document.createElement("iframe");
  marco.hidden = true;
  marco.srcdoc = html.replace("<body>", "<body><script>window.__fx=" + JSON.stringify(fx) + ";(" + stub.toString() + ")();<" + "/script>");
  document.body.appendChild(marco);
  try {
    await until(() => marco.contentDocument?.querySelector("#app"), "la app en inglés", 5000);
    marco.contentWindow.location.hash = "#aire";
    const doc = marco.contentDocument;
    // El enlace a Equipos sólo existe en el estado del equipo de aire.js (aire.js:228); la tarjeta «Ahora» (comun-base.js:465) no tiene enlace.
    const enlace = await until(() => [...doc.querySelectorAll('#app a[href="#dispositivos"]')].find((a) => a.parentElement?.getAttribute("role") === "status"), "el enlace a Equipos en inglés", 5000);
    const estado = enlace.parentElement.textContent;
    assert(estado.includes("«Configure outputs»") && estado.includes("«Air»"), "falta «Configure outputs» o «Air» entre «»: " + estado.slice(0, 200));
    doc.querySelector("[data-aire-accion='camino-buscar']")?.click();
    const accion = await until(() => doc.querySelector("[data-aire-accion='buscar']"), "el panel buscar en inglés");
    // Tarjetas de aire.js sin la «Ahora» (control), que trae el texto de comun-base.js.
    const tarjetas = [...doc.querySelectorAll("#app .aire-card")].filter((c) => c.getAttribute("data-aire-seccion") !== "control");
    assert(tarjetas.some((c) => c.contains(accion)), "el panel Buscar quedó fuera de las tarjetas de aire");
    const curvas = tarjetas.map((c) => c.textContent).join(" ").match(/[“”]/g) || [];
    assert(curvas.length === 0, "quedan comillas curvas en inglés: " + curvas.length);
  } finally {
    marco.remove();
    if (idiomaPrevio === null) localStorage.removeItem("cp-web:idioma"); else localStorage.setItem("cp-web:idioma", idiomaPrevio);
  }
});
