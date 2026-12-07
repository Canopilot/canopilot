  // Un manual con plazo, con la fila de Estado abierta, tiene
  // una sola cuenta regresiva y una sola forma de volver a automático (cerrada, «Volver a automático»; abierta, AUTO).
  await test("un manual con plazo, con la fila abierta, tiene una cuenta y una sola vuelta a automático", async () => {
    const key = "ra14/rele";
    await conEstado((fx) => {
      fx.devices = {total: 1, new: 0, responding: 1, pending: [], silent: []};
      fx.outputs = [{key, on: true, observed: true, owner: "manual", cause: "", manual: true, manual_remaining_s: 600, since_s: 30,
        manual_cmd: {on: true}, effective_command: {on: true}, command: {on: true, cause: "manual"}, reported: {on: true, on_age_s: 2}}];
    }, async () => {
      const fila = await until(() => $(`details.salida[data-key='${key}']`), "la fila en Estado");
      const caja = fila.parentElement;
      const contar = () => ({cuentas: $$(".cuenta", caja).filter(visible).length,
        vueltas: $$("button", caja).filter((b) => visible(b) && (/^Volver a automático$/.test(b.textContent.trim()) || b.dataset.modo === "AUTO")).length});
      let n = contar();
      assert(n.cuentas === 1 && n.vueltas === 1, "cerrada: " + JSON.stringify(n));
      fila.open = true;
      await sleep(50);
      n = contar();
      assert(n.cuentas === 1, "abierta, cuentas: " + n.cuentas + " · " + raTexto(caja));
      assert(n.vueltas === 1, "abierta, vueltas a automático: " + n.vueltas);
    }, "estado", {devices: {devices: [raEquipo("ra14")]}});
  });
