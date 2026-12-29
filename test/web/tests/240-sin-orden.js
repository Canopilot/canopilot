  // Una salida que el master no maneja (sin dueño y sin orden:
  // owner "" y command null, como la publica el master con apagar_sin_dueno:false) no lleva «Auto». Muestra sólo lo que
  // informa el equipo.
  // Una declaración por línea: armar.mjs reconoce sólo el primer nombre de cada const.
  const raNorma = (t) => (t || "").replace(/\s+/g, " ").trim();
  const raTexto = (el) => raNorma(el?.textContent);
  const raEquipo = (id, rol = "extractor") => ({id, label: "Rev " + id, driver: "esphome", kind: "potencia", status: "confirmed", host: "192.0.2.76",
    port: 80, seen: ["switch/rele"], settings: [], links: [{entity: "switch/rele", key: id + "/rele", role: rol}]});

  await test("una salida sin dueño y sin orden muestra lo que informa el equipo, sin «Auto», en Equipos y en Estado", async () => {
    for (const [observado, pastilla, pastillaEstado] of [[true, "ON", "Prendida"], [false, "OFF", "Apagada"]]) {
      const salida = {key: "ra6/rele", on: observado, observed: observado, owner: "", cause: "", manual: false, command: null, effective_command: null,
        reported: {on: observado, on_age_s: 5}};
      await conEstado((fx) => {
        fx.devices = {total: 1, new: 0, responding: 1, pending: [], silent: []};
        fx.outputs = [salida];
      }, async () => {
        const tarjeta = await until(() => $('[data-device-id="ra6"]'), "ficha del equipo");
        tarjeta.open = true;
        const enEquipos = await until(() => $('[data-output-key="ra6/rele"] [data-evidencia-salida]', tarjeta), "la evidencia en Equipos");
        assert(raTexto($(".pill", enEquipos)) === pastilla, "Equipos: «" + raTexto(enEquipos) + "» (esperaba la pastilla «" + pastilla + "»)");
        assert(!/Auto/.test(raTexto(enEquipos)), "Equipos dice Auto: " + raTexto(enEquipos));
        await abrir("estado");
        const fila = await until(() => $("[data-key='ra6/rele']"), "la fila en Estado");
        assert(raTexto($("summary [data-salida-estado]", fila)) === pastillaEstado, "Estado: «" + raTexto($("summary", fila)) + "»");
        assert(!/Auto ·/.test(raTexto($("summary", fila))), "Estado dice Auto: " + raTexto($("summary", fila)));
      }, "dispositivos", {devices: {devices: [raEquipo("ra6")]}});
    }
  });
