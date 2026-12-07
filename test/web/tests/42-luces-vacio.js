// Secado a 0 h no presenta un horario, el nivel vacío no queda a la mitad y rampa/espera dicen la unidad.
await test("luces: 0 h no usa la hora, el nivel vacio no queda al medio y la rampa dice la unidad", async () => {
    const fase = (name, minutes, on) => ({name, lights_on: on, light_minutes: minutes, day: {temp: 25, vpd: 1.2}, night: {temp: 20, rh: 60}});
    const datos = {
      phases: {active: "secado", scheduled: null, phases: [fase("secado", 0, "08:00"), fase("vege", 1080, "06:00")]},
      room: {id: "cuarto", light_mode: "schedule", on_lux: 300, off_lux: 100, leaf_offset: 0},
      state: {room: "Cuarto", time: {valid: true, local: "2026-11-05 12:00:00", epoch: 1}, phase: "secado", light: {state: "off"}, outputs: [], sensors: [], controllers: []},
      devices: {devices: [{id: "pot", status: "ok", driver: "esphome", settings: [
        {entity: "switch/Escalonar lamparas", name: "Escalonar lámparas", kind: "switch", value: 1},
        {entity: "number/Espera entre lamparas", name: "Espera entre lámparas", kind: "number", value: 60, min: 0.5, max: 120, unit: "s"},
        {entity: "number/Rampa luces", name: "Rampa luces", kind: "number", value: 60, min: 0, max: 300, unit: "s"}
      ], links: [{entity: "switch/Lamparas", key: "pot/lamparas", role: ""}, {entity: "light/Luces dim", key: "pot/dim", role: "luz", dimmable: true}]}]},
      rules: {rules: []}
    };
    const fetchPrevio = window.fetch;
    window.fetch = (u, o) => {
      const url = String(u);
      const i = url.indexOf("/cp/api/");
      const path = i >= 0 ? url.slice(i + 8).split("?")[0] : "";
      if (Object.prototype.hasOwnProperty.call(datos, path) && !(o && o.method && o.method !== "GET"))
        return Promise.resolve(new Response(JSON.stringify(datos[path]), {status: 200, headers: {"Content-Type": "application/json"}}));
      return fetchPrevio(u, o);
    };
    try {
      await abrir("luces");
      const secado = $("[data-fase-luz=secado]");
      assert(secado.textContent.includes("Sin luz") && !secado.textContent.includes("08:00"), "se muestra la hora de encendido con 0 h");
      const vege = $("[data-fase-luz=vege]");
      assert(vege.textContent.includes("06:00") && !vege.textContent.includes("%"), "el resumen perdió el horario o inventó un nivel");
      await abrir("fases");
      const tarjeta = $("[data-fase-editor=secado]");
      const hora = campo(tarjeta, "Prenden a las");
      assert(hora && hora.disabled && !visible(hora), "con 0 h la hora de encendido sigue activa");
      const nivel = $(".nivel-luz", tarjeta);
      const deslizador = $('input[type="range"]', nivel);
      assert(nivel && nivel.classList.contains("vacio") && deslizador.disabled && deslizador.value === deslizador.min, "el nivel vacío no quedó neutro");
      const tinta = getComputedStyle(deslizador).accentColor;
      assert(tinta === "transparent" || tinta === "rgba(0, 0, 0, 0)", "el relleno del nivel vacío sigue a la vista: " + tinta);
      await abrir("luces");
      const texto = $("#app").textContent;
      assert(texto.includes("Rampa luces (s)"), "la rampa no dice la unidad: " + texto);
      assert(texto.includes("Espera entre lámparas (s)"), "la espera no dice la unidad");
    } finally {
      window.fetch = fetchPrevio;
    }
});
