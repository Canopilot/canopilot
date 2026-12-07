  // En Equipos, el desacuerdo era una pastilla roja y un
  // aire confirmado decía su modo («Modo reportado: Frío»). La evidencia única los perdió (warn y texto gris; «Auto · ON»).
  // Vuelven: el desacuerdo en rojo, también en Estado (misma evidencia), y el aire confirmado dice el modo.
  await test("el desacuerdo se ve en rojo en Equipos y en Estado, y un aire confirmado dice su modo", async () => {
    await conEstado((fx) => {
      fx.devices = {total: 1, new: 0, responding: 1, pending: [], silent: []};
      fx.outputs = [{key: "ra12/rele", on: true, observed: false, owner: "base", cause: "", manual: false, command: {on: true, cause: ""},
        effective_command: {on: true}, reported: {on: false, on_age_s: 30}}];
    }, async () => {
      const tarjeta = await until(() => $('[data-device-id="ra12"]'), "ficha del equipo");
      tarjeta.open = true;
      const ev = await until(() => $('[data-output-key="ra12/rele"] [data-evidencia-salida]', tarjeta), "la evidencia en Equipos");
      assert($(".pill", ev).classList.contains("bad"), "la pastilla del desacuerdo no es roja: " + $(".pill", ev).className);
      const texto = [...ev.querySelectorAll("span")].find((x) => /distinto de la orden/.test(x.textContent));
      const gris = getComputedStyle($(".mute", ev)).color;
      assert(texto && getComputedStyle(texto).color !== gris, "el desacuerdo sigue en gris: " + (texto ? getComputedStyle(texto).color : "sin texto"));
      await abrir("estado");
      const fila = await until(() => $("[data-key='ra12/rele']"), "la fila en Estado");
      assert($("summary [data-salida-estado]", fila).classList.contains("bad"), "en Estado el desacuerdo no es rojo");
    }, "dispositivos", {devices: {devices: [raEquipo("ra12")]}});
    await conEstado((fx) => {
      fx.devices = {total: 1, new: 0, responding: 1, pending: [], silent: []};
      fx.outputs = [{key: "ra12/rele", climate: true, on: true, observed: true, owner: "base", cause: "", manual: false,
        command: {on: true, mode: "cool", cause: ""}, effective_command: {on: true, mode: "cool"},
        reported: {on: true, on_age_s: 3, mode: "cool", mode_age_s: 3}}];
    }, async () => {
      const tarjeta = await until(() => $('[data-device-id="ra12"]'), "ficha del equipo");
      tarjeta.open = true;
      const ev = await until(() => $('[data-output-key="ra12/rele"] [data-evidencia-salida]', tarjeta), "la evidencia del aire");
      assert(/Modo reportado: Frío/.test(raTexto(ev)), "el aire confirmado no dice el modo: " + raTexto(ev));
    }, "dispositivos", {devices: {devices: [raEquipo("ra12")]}});
  });
