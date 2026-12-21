// Después de tocar un deslizador o una casilla el foco queda ahí. En una tablet fija eso no puede congelar Estado.
await test("estado: con el foco en el nivel o en «Sin vencimiento» las lecturas y las salidas siguen al día", async () => {
  const ms0 = STATE_MS;
  STATE_MS = 300;
  try {
    await conEstado((fx) => {
      fx.light = {...(fx.light || {}), power: {key: "diseno/alimentacion", maintenance: false}, state: "on"};
      fx.controllers = [{id: "temp", variable: "temp", active: false, why: "in_band", no_data: false, value: 24, target: 24}];
      fx.outputs = [{key: "diseno/luz", on: true, manual: false, cause: "luz:horario", dimmable: true, observed: true, reported: {on: true, level: 60}},
        {key: "diseno/vent", on: false, manual: false, cause: "", observed: false}];
    }, async (fx) => {
      const temp = () => $(".metric.temp").innerText, vent = () => salida("diseno/vent").innerText;
      // «Sin vencimiento» está en el pliegue de la duración, que sobrevive al repintado.
      abrirDuracion(salida("diseno/vent"));
      await until(() => drafts["abierto:diseno/vent"], "abrir la duración");
      let valor = 26;
      for (const [nombre, control] of [["el nivel", () => $("[data-nivel-salida]", salida("diseno/luz"))],
        ["«Sin vencimiento»", () => $('[data-draft="forever:diseno/vent"]', salida("diseno/vent"))]]) {
        control().focus();
        assert(document.activeElement === control(), nombre + " no tomó el foco");
        const antes = vent();
        valor += 1;
        fx.controllers[0].value = valor;
        fx.outputs[1].on = fx.outputs[1].observed = !fx.outputs[1].on;
        await until(() => temp().includes(valor + "\u00a0°C"), "la temperatura nueva con el foco en " + nombre, 3000);
        assert(vent() !== antes, "la salida quedó como estaba con el foco en " + nombre + ": " + antes);
        assert(document.activeElement === control(), "perdió el foco " + nombre);
      }
      // Los minutos sí se están escribiendo: ese campo no se rehace.
      const minutos = $("input[type=number]", salida("diseno/vent"));
      minutos.disabled = false;
      minutos.focus();
      assert(document.activeElement === minutos, "los minutos no tomaron el foco");
      fx.controllers[0].value = 31;
      await sleep(900);
      assert(minutos.isConnected && document.activeElement === minutos, "rehízo el campo que se estaba escribiendo");
    }, "estado", {controllers: {controllers: [{id: "temp", variable: "temp", band: 1}]},
      devices: {devices: [{id: "diseno", driver: "esphome", links: [{key: "diseno/luz", role: "luz", entity: "light/luz"}, {key: "diseno/vent", role: "ventilador", entity: "switch/vent"}]}]}});
  } finally { STATE_MS = ms0; }
});
