  // La fila de Estado sale de evidenciaSalida (sin `discrepa`). En la gracia del master
  // (command_pending) no hay problema todavía: la fila abierta no repite «Sin confirmar».
  await test("en la gracia del master, la fila abierta de Estado dice «Sin confirmar» una sola vez", async () => {
    await conEstado((fx) => {
      fx.devices = {total: 1, new: 0, responding: 1, pending: [], silent: []};
      fx.outputs = [{key: "ra8/rele", on: true, observed: false, owner: "base", cause: "", manual: false, command_pending: true,
        command: {on: true, cause: ""}, effective_command: {on: true}, reported: {on: false, on_age_s: 1}}];
    }, async () => {
      const fila = await until(() => $("details.salida[data-key='ra8/rele']"), "la fila en Estado");
      fila.open = true;
      assert(raTexto($("summary [data-salida-estado]", fila)) === "Sin confirmar", "pastilla: " + raTexto($("summary", fila)));
      const veces = (raTexto(fila).match(/Sin confirmar/g) || []).length;
      assert(veces === 1, "«Sin confirmar» " + veces + " veces: " + raTexto(fila));
    }, "estado", {devices: {devices: [raEquipo("ra8")]}});
  });
