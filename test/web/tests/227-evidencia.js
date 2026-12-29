  // La evidencia de una orden es la misma en Estado y en Equipos (evidenciaSalida):
  // la orden, si el equipo la confirma, hace cuánto informó y el bloqueo.
  const p5eSalida = (extra = {}) => ({key: "ev5/rele", on: true, observed: true, owner: "base", cause: "", manual: false,
    reported: {on: true, on_age_s: 7}, ...extra});
  const p5eEquipo = {id: "ev5", label: "Evidencia", driver: "esphome", kind: "potencia", status: "confirmed", host: "192.0.2.75",
    port: 80, seen: ["switch/rele"], settings: [], links: [{entity: "switch/rele", key: "ev5/rele", role: "extractor"}]};
  const p5eNorma = (t) => t.replace(/\s+/g, " ").trim(), p5eTexto = (el) => p5eNorma(el?.textContent || "");

  await test("Estado y Equipos muestran la misma evidencia de la orden: orden, confirmación, informado hace N s y bloqueo", async () => {
    const casos = [
      ["confirmada", p5eSalida(), "Auto · ON", "Auto · ON · informado " + textoEdadLectura(7), "Prendida"],
      ["informa otra cosa", p5eSalida({observed: false, reported: {on: false, on_age_s: 40}}), "Auto · ON",
        "Auto · ON · Estado reportado distinto de la orden · informado " + textoEdadLectura(40), "Apagada"],
      ["sin estado", p5eSalida({observed: null, reported: {on: null, on_age_s: null}}), "Sin confirmar", "Sin confirmar · Salida: sin estado reportado", "Sin confirmar"],
      ["bloqueada", p5eSalida({on: false, observed: false, reported: {on: false, on_age_s: 3}, command: {on: false, cause: "interlock deshumidificador", block: "co2_interlock"},
        effective_command: {on: false}}), "Auto · OFF", "Auto · OFF · informado " + textoEdadLectura(3) + " · Motivo: Bloqueo de deshumidificador", "Apagada"]];
    for (const [nombre, salida, pastilla, conEspacios, pastillaEstado] of casos) {
      const evidencia = p5eNorma(conEspacios);
      await conEstado((fx) => {
        fx.devices = {total: 1, new: 0, responding: 1, pending: [], silent: []};
        fx.outputs = [salida];
      }, async () => {
        const tarjeta = await until(() => $('[data-device-id="ev5"]'), "ficha del equipo");
        tarjeta.open = true;
        const enEquipos = await until(() => $('[data-output-key="ev5/rele"] [data-evidencia-salida]', tarjeta), nombre + ": la evidencia en Equipos");
        assert(p5eTexto(enEquipos) === evidencia, nombre + ", Equipos: «" + p5eTexto(enEquipos) + "» (esperaba «" + evidencia + "»)");
        await abrir("estado");
        const fila = await until(() => $("[data-key='ev5/rele']"), nombre + ": la fila en Estado");
        const enEstado = $("summary [data-salida-estado]", fila);
        // Estado dice lo reportado («Prendida», «Apagada», «Sin confirmar»); la orden («Auto · ON») queda en Equipos.
        assert(p5eTexto(enEstado) === pastillaEstado && p5eTexto($(".pill", enEquipos)) === pastilla,
          nombre + ", Estado «" + p5eTexto(enEstado) + "» (esperaba «" + pastillaEstado + "») y Equipos «" + p5eTexto($(".pill", enEquipos)) + "» (esperaba «" + pastilla + "»)");
        // Abierta, la fila que no confirma muestra la misma evidencia que Equipos.
        if (pastilla === "Sin confirmar") assert(p5eTexto($("[data-evidencia-salida]", fila)) === evidencia,
          nombre + ", Estado abierto: «" + p5eTexto($("[data-evidencia-salida]", fila)) + "»");
      }, "dispositivos", {devices: {devices: [p5eEquipo]}});
    }
  });
