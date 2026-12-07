// Atajos: un destino sin salidas enlaza a su selector de rol; con salida, no. Guía: con reglas o atajos pendientes no ofrece Terminar y lista lo pendiente. Usa sólo helpers de 00-comun.js y restaura fetch en finally.
await test("atajos: un destino sin salidas enlaza a su rol; uno con salida no muestra el enlace", () => conAtajos(async () => {
  await abrir("atajos");
  const filaDe = (destino, f) => $('[data-shortcut-target="' + destino + '"]', f)?.closest(".atajo-accion");
  const enlace = await until(() => {
    const f = $('[data-shortcut-editor="fumigar"]');
    if (f && !f.open) f.open = true;
    const a = filaDe("ventilador", f)?.querySelector("[data-shortcut-rol]");
    return a && !a.hidden && visible(a) ? a : null;
  }, "el enlace del destino ventilador, que no tiene salidas");
  assert(enlace.getAttribute("href") === "#dispositivos?rol=ventilador", "el enlace no lleva al rol ventilador: " + enlace.getAttribute("href"));
  assert(/^Elegí qué salida es «.+» →$/.test(enlace.textContent.trim()), "el texto del enlace no es el esperado: " + enlace.textContent);
  const conSalida = filaDe("luz", $('[data-shortcut-editor="fumigar"]')).querySelector("[data-shortcut-rol]");
  assert(conSalida.hidden, "el destino luz tiene salida y no debería ofrecer el enlace");
}, {devices: [{id: "atajo", driver: "esphome", links: [{key: "atajo/luz", role: "luz", entity: "light/luz"}]}]}));

await test("guía: las reglas y atajos pendientes quedan en Avisos al cerrar la guía", async () => {
  localStorage.removeItem("cp-web:hitos-arranque");  // el hito de un test anterior no cuenta
  const state = await get("state");
  Object.assign(state, {room: "cuarto", sensors: [], outputs: [], controllers: [], devices: {silent: []}, shortcut: null});
  const clima = {id: "g86-clima", status: "confirmed", room: "cuarto", driver: "esphome", kind: "clima", host: "127.0.0.1", port: 9310,
    units: {"sensor/Temperatura clima_sht3x_44": "°C", "sensor/Humedad clima_sht3x_44": "%"},
    seen: ["sensor/Temperatura clima_sht3x_44", "sensor/Humedad clima_sht3x_44"], settings: [],
    links: [{entity: "sensor/Temperatura clima_sht3x_44", key: "g86-clima/sht3x_44/temp", role: ""},
      {entity: "sensor/Humedad clima_sht3x_44", key: "g86-clima/sht3x_44/rh", role: ""}]};
  const potencia = {id: "g86-pot", status: "confirmed", room: "cuarto", driver: "esphome", kind: "potencia", host: "127.0.0.1", port: 9312,
    seen: ["switch/Salida 2"], settings: [], links: [{entity: "switch/Salida 2", key: "g86-pot/salida_2", role: "extractor"}]};
  state.sensors = [{key: "g86-clima/sht3x_44/temp", value: 24, age_s: 0}];
  state.outputs = [{key: "g86-pot/salida_2", on: true, observed: true, manual: false, owner: "", cause: "",
    command: {cause: "prueba"}, effective_command: {on: true}}];
  const datos = {state, devices: {devices: [clima, potencia]}, controllers: {controllers: []}, virtuals: {virtuals: []},
    shortcuts: {shortcuts: [{id: "fumigar", name: "Fumigar", actions: [{target: "ventilador", do: "off"}, {target: "luz", do: "off"}]}]},
    rules: {rules: [{id: "g86-luz", name: "Fuga de luz", enabled: true, when: {kind: "sensor", key: "g86-clima/sht3x_44/temp"},
      do: [{kind: "switch", output: "g86-pot/lamparas", on: false}]}]}};
  const f0 = window.fetch;
  window.fetch = (url, opciones) => {
    const ruta = new URL(url, location.href).pathname.replace(/^\/cp\/api\//, "");
    if (opciones?.method !== "POST" && Object.hasOwn(datos, ruta)) return Promise.resolve(new Response(JSON.stringify(datos[ruta]), {status: 200}));
    return f0(url, opciones);
  };
  try {
    await abrir("estado", true);
    assert(!$("[data-arranque-paso]"), "la guía sigue visible después de verificar");
    const avisos = tarjeta("Avisos");
    const reglas = await until(() => $("[data-arranque-reglas]", avisos), "Avisos lista la regla pendiente");
    assert(/Fuga de luz/.test(reglas.textContent), "la regla pendiente no aparece por nombre: " + reglas.textContent);
    const atajos = await until(() => $("[data-arranque-atajos]", avisos), "Avisos lista el atajo con destinos sin salida");
    assert(/Fumigar/i.test(atajos.textContent), "el atajo pendiente no aparece por nombre: " + atajos.textContent);
    assert(atajos.querySelector('a[href="#control/atajos"]'), "falta el enlace a Control › Atajos");
  } finally {
    window.fetch = f0;
  }
});
