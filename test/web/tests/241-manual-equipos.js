  // El manual en Equipos dice hace cuánto informó el equipo y, si el master no puede
  // cumplirlo, el motivo, como la evidencia de una salida en automático. De dónde vino lo cubre
  // manual_by en 292-manual-origen.js; estos casos no lo traen.
  await test("el manual en Equipos dice hace cuánto informó el equipo y el motivo del bloqueo", async () => {
    const casos = [
      ["confirmado", {on: true, observed: true, manual_cmd: {on: true}, effective_command: {on: true}, command: {on: true, cause: "manual"},
        reported: {on: true, on_age_s: 12}}, "informado " + textoEdadLectura(12)],
      ["bloqueado", {on: false, observed: false, manual_cmd: {on: true}, effective_command: {on: false}, command: {on: false, cause: "interlock deshumidificador"},
        reported: {on: false, on_age_s: 4}}, "Motivo: Bloqueo de deshumidificador"]];
    for (const [nombre, extra, esperado] of casos) {
      await conEstado((fx) => {
        fx.devices = {total: 1, new: 0, responding: 1, pending: [], silent: []};
        fx.outputs = [{key: "ra7/rele", owner: "manual", cause: "", manual: true, manual_remaining_s: null, since_s: 30, ...extra}];
      }, async () => {
        const tarjeta = await until(() => $('[data-device-id="ra7"]'), "ficha del equipo");
        tarjeta.open = true;
        const manual = await until(() => $('[data-output-key="ra7/rele"] [data-confirmacion-manual]', tarjeta), nombre + ": el manual en Equipos");
        assert(raTexto(manual).includes(raNorma(esperado)), nombre + ": «" + raTexto(manual) + "» (esperaba «" + raNorma(esperado) + "»)");
      }, "dispositivos", {devices: {devices: [raEquipo("ra7")]}});
    }
  });
