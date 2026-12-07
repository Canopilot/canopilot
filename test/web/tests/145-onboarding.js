// La guía cierra al verificar una salida. Los pendientes se leen en Avisos.
const SAL145 = {a: "g145-pot/salida_2", b: "g145-pot/salida_3"};
const ATAJO145 = {id: "humo", name: "Humo", minutes: 10, actions: [{target: "humidificador", do: "off"}]};
const salida145 = (key, verificada) => ({key, on: true, observed: verificada, manual: false, owner: "", cause: "",
  command: {cause: "prueba"}, effective_command: {on: true}});
const enlace145 = (n, rol) => ({entity: "switch/Salida " + n, key: "g145-pot/salida_" + n, role: rol});

// Un cuarto con Clima vigente y dos salidas asignadas (extractor y ventilador). fn(datos, potencia) los modifica entre visitas.
const cuarto145 = async (room, fn) => {
  const state = await get("state");
  Object.assign(state, {room, sensors: [{key: "g145-clima/sht3x_44/temp", value: 24, age_s: 0}], outputs: [], controllers: [],
    devices: {silent: []}, shortcut: null});
  const clima = {id: "g145-clima", status: "confirmed", room, driver: "esphome", kind: "clima", host: "127.0.0.1", port: 9310,
    units: {"sensor/Temperatura clima_sht3x_44": "°C"}, seen: ["sensor/Temperatura clima_sht3x_44"], settings: [],
    links: [{entity: "sensor/Temperatura clima_sht3x_44", key: "g145-clima/sht3x_44/temp", role: ""}]};
  const potencia = {id: "g145-pot", status: "confirmed", room, driver: "esphome", kind: "potencia", host: "127.0.0.1", port: 9312,
    seen: ["switch/Salida 2", "switch/Salida 3"], settings: [], links: [enlace145(2, "extractor"), enlace145(3, "ventilador")]};
  const datos = {state, devices: {devices: [clima, potencia]}, controllers: {controllers: []}, virtuals: {virtuals: []},
    shortcuts: {shortcuts: []}, rules: {rules: []}};
  const f0 = window.fetch;
  window.fetch = (url, opciones) => {
    const ruta = new URL(url, location.href).pathname.replace(/^\/cp\/api\//, "");
    if (opciones?.method !== "POST" && Object.hasOwn(datos, ruta)) return Promise.resolve(new Response(JSON.stringify(datos[ruta]), {status: 200}));
    return f0(url, opciones);
  };
  try { await fn(datos, potencia); } finally {
    window.fetch = f0;
    const hitos = hitosArranque();
    delete hitos[room];
    localStorage.setItem(CLAVE_HITOS, JSON.stringify(hitos));
  }
};
const guia145 = () => $("[data-arranque-paso]");
await test("hito: una salida verificada cierra la guía aunque quede un atajo pendiente", () => cuarto145("sala-a", async (datos) => {
  datos.shortcuts = {shortcuts: [ATAJO145]};
  datos.state.outputs = [salida145(SAL145.a, false), salida145(SAL145.b, false)];
  await abrir("estado", true);
  assert(guia145()?.dataset.arranquePaso === "verificar", "falta la guía para verificar una orden");
  datos.state.outputs[0].observed = true;
  await abrir("estado", true);
  assert(!guia145(), "la guía reapareció después de verificar");
  assert(/Humo/.test($("[data-arranque-atajos]", tarjeta("Avisos"))?.textContent || ""), "falta el atajo pendiente en Avisos");
  assert(hitosArranque()["sala-a"]?.key === SAL145.a, "se perdió la primera salida verificada");
  datos.state.outputs = [salida145(SAL145.a, false), salida145(SAL145.b, true)];
  await abrir("estado", true);
  assert(!guia145() && hitosArranque()["sala-a"]?.key === SAL145.a, "otra salida reemplazó el hito");
}));

await test("hito: un pendiente resuelto desaparece de Avisos y la guía queda cerrada", () => cuarto145("sala-b", async (datos) => {
  datos.state.outputs = [salida145(SAL145.a, true), salida145(SAL145.b, false)];
  await abrir("estado", true);
  assert(!guia145() && !$("[data-arranque-atajos]"), "quedó una guía o un aviso sin pendiente");
  datos.shortcuts = {shortcuts: [ATAJO145]};
  await abrir("estado", true);
  assert(!guia145() && $("[data-arranque-atajos]"), "el pendiente reabrió la guía o no se mostró");
  datos.shortcuts = {shortcuts: []};
  await abrir("estado", true);
  assert(!guia145() && !$("[data-arranque-atajos]"), "quedó visible el pendiente resuelto");
}));
