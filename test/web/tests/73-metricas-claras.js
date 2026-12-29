// una banda por tarjeta y rótulos para cada lectura.
await test("metricas: CO₂ usa la banda del ambiente también por arriba", async () => {
  const e = colorLectura("co2", 900, 800, {band: 100});
  assert(e.clase === "warn" && !e.texto.includes("En objetivo"), "900 ppm aparece en objetivo: " + JSON.stringify(e));
  assert(colorLectura("co2", 850, 800, {band: 100}).clase === "ok", "el borde superior no es inclusivo");
  // tarjetaObjetivoHoy devuelve nodo: una fila por franja con barra y porcentaje, no una frase de estado.
  const pie = tarjetaObjetivoHoy([["temp", {today: {day_in: 0, day_total: 64}}]]);
  assert(pie && pie.querySelector(".barra-banda") && pie.querySelector(".en-banda-fila b")?.textContent === "0 %", "el porcentaje histórico no sale como fila de banda: " + (pie && pie.textContent));
  assert(tarjetaObjetivoHoy([["temp", {today: {day_in: 0, day_total: 32, night_in: 0, night_total: 0}}]]) === null,"el primer día muestra «día 0 %» con media hora de datos");
});

await test("metricas: el promedio y la lectura local tienen rótulos distintos", async () => {
  const state = await get("state"), phases = await get("phases"), devices = await get("devices");
  state.controllers = [{id: "vpd-prueba", name: "VPD sala", variable: "vpd", value: 1.22, target: 1, why: "out_of_band", members: {used: 2, expected: 2}}];
  state.sensors = [{key: "clima/vpd", value: 0.21, age_s: 1}, {key: "clima/temp", value: 25, age_s: 1}, {key: "clima/rh", value: 60, age_s: 1}];
  state.leaf_offset_now = 0;
  const data = {state, phases, devices, controllers: {controllers: [{id: "vpd-prueba", name: "VPD sala", variable: "vpd", band: 0.1, source: {op: "average", points: ["clima", "otro"]}, outputs: []}]}};
  const previo = window.fetch;
  window.fetch = (u, o) => {
    const path = String(u).split("/cp/api/")[1]?.split("?")[0];
    return data[path] && (!o?.method || o.method === "GET") ? Promise.resolve(new Response(JSON.stringify(data[path]), {status: 200})) : previo(u, o);
  };
  try {
    await abrir("estado");
    const card = $(".metric.vpd");
    // Opción B: sin la línea «Control …»; el número grande es el del ambiente y la lectura local va con su nombre.
    assert(!card.textContent.includes("Control VPD sala"), "volvió la línea de Control: " + card.textContent);
    assert(!card.querySelector("[data-lectura-sensor]"), "volvió la línea con la lectura local (el dueño la sacó, 02-12)");
    // VPD alto sin equipo para subir la humedad: el chip marca el desvío y el pie no agrega texto.
    assert(!card.textContent.includes("No hay equipo para"), "volvió la aclaración de falta de equipo: " + card.textContent);
    assert(!$(".metric.rh").textContent.includes("VPD fuera del objetivo"), "humedad sigue hablando del estado del VPD");
  } finally { window.fetch = previo; }
});

await test("metricas: Guardado conserva los cuatro destinos y el banner cabe en 390 px", async () => {
  await abrir("estado");
  const nav = $(".nav-bottom"), before = [...nav.querySelectorAll("a,button")].map((e) => e.getBoundingClientRect().top);
  toast("Guardado");
  const after = [...nav.querySelectorAll("a,button")].map((e) => e.getBoundingClientRect().top);
  assert(after.every((top, i) => top === before[i]), "el toast mueve los destinos del menú");
  const globo = $(".toast"), r = globo.getBoundingClientRect();
  assert([...nav.querySelectorAll("a,button")].every((e) => { const b = e.getBoundingClientRect(); return r.bottom <= b.top || r.top >= b.bottom; }), "Guardado tapa un destino");
  globo.remove();
  pintarClaveFabrica(true);
  const banner = $("#clave-fabrica"), text = banner.querySelector("span").getBoundingClientRect(), link = banner.querySelector("a").getBoundingClientRect();
  assert(Math.abs(text.top - link.top) < 8, "el banner ocupa dos líneas");
  pintarClaveFabrica(false);
});
