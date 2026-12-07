  // Reinicios de nodos: la ficha dice cuánto lleva prendido o cuántas veces se reinició en la última hora, con el motivo.
  {
    await test("reinicios: la ficha muestra el chip, cuánto lleva prendido, el chip del nodo y cada reinicio con su motivo", async () => {
      const devs = await get("devices");
      const d0 = devs.devices.find((d) => d.status !== "new");
      const conReinicios = JSON.parse(JSON.stringify(devs));
      Object.assign(conReinicios.devices.find((x) => x.id === d0.id), {uptime_s: 125, chip_temp_c: 51.5, reset_reason: "Brownout Reset",
        restarts_hour: 2, restarts: [{epoch: null, age_s: 900, reason: null}, {epoch: null, age_s: 125, reason: "Brownout Reset"}]});
      await conEstado(() => {}, async () => {
        const card = await until(() => $(`#app [data-device-id="${d0.id}"]`), "la ficha del equipo");
        assert(/2 reinicios en la última hora/.test(card.textContent), "chip: " + card.textContent);
        const det = $("[data-reinicios]", card);
        assert(det, "falta el detalle de reinicios en Conexión");
        const t = det.textContent;
        assert(t.includes("Prendido hace 2 min") && t.includes("chip a 51,5 °C") && t.includes("motivo del último arranque: Brownout Reset"), "detalle: " + t);
        assert(t.includes("Reinicios vistos (2)") && t.includes("sin motivo"), "lista: " + t);
      }, "dispositivos", {devices: conReinicios});
    });

    await test("reinicios: sin reinicios en la hora el chip dice cuánto lleva prendido", async () => {
      const devs = await get("devices");
      const d0 = devs.devices.find((d) => d.status !== "new");
      const prendido = JSON.parse(JSON.stringify(devs));
      Object.assign(prendido.devices.find((x) => x.id === d0.id), {uptime_s: 7200, restarts_hour: 0, restarts: []});
      await conEstado(() => {}, async () => {
        const card = await until(() => $(`#app [data-device-id="${d0.id}"]`), "la ficha del equipo");
        const chip = $(".conexion-equipo .reinicios-chip", card);
        assert(chip?.textContent === "prendido hace 2 h" && !chip.classList.contains("warning"), "falta el chip de uptime sin aviso en Conexión");
        assert(!$(".reinicios-chip", $("summary", card)), "el uptime vuelve a ocupar la fila plegada");
      }, "dispositivos", {devices: prendido});
    });

    await test("reinicios: Ajustes › Avisos tiene el tope por hora, de fábrica 3", async () => {
      await abrir("ajustes");
      const input = campo(tarjeta("Avisos"), "Nodo que se reinicia: avisar con más de (por hora)");
      assert(input && input.value === "3", "valor: " + (input && input.value));
    });
  }
