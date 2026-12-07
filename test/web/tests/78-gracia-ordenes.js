await test("fila, orden manual y resumen respetan la gracia de command_pending", async () => {
  const devices = {devices: [{id: "pot", display_name: "Tablero", status: "confirmed", driver: "esphome",
    seen: [], settings: [], links: [
      {key: "pot/luz", entity: "light/luz", role: "luz"},
      {key: "pot/extractor", entity: "switch/extractor", role: "extractor"}
    ]}]};
  const sondeo = STATE_MS;
  STATE_MS = 80;
  try {
    await conEstado((s) => {
      s.devices = {total: 1, new: 0, responding: 1, pending: [], silent: []};
      s.outputs = [
        {key: "pot/luz", on: false, observed: true, owner: "atajo", cause: "Fumigar", command_pending: true,
          manual: false, command: {on: false, cause: "Fumigar"}, effective_command: {on: false},
          reported: {on: true, on_age_s: 0}},
        {key: "pot/extractor", on: true, observed: null, owner: "manual", cause: "manual", command_pending: true,
          manual: true, manual_cmd: {on: true}, command: {on: true, cause: "manual"}, effective_command: {on: true},
          reported: {on: null, on_age_s: null}}
      ];
    }, async (s) => {
      // La fila cerrada dice el problema en el ícono (aria-label); el detalle de la manual, en su segunda pastilla.
      const fila = () => {
        const s = $("[data-key='pot/luz'] > summary");
        return s && {textContent: s.textContent + " " + ($(".salida-aviso", s)?.getAttribute("aria-label") || "")};
      };
      const manual = () => $$(".manual-confirmacion", $("[data-key='pot/extractor']")).pop();
      await until(() => fila() && manual(), "filas de salida");
      assert(/apagadas por Fumigar/i.test($(".luz-aviso")?.textContent || ""), "el resumen perdió el nombre del atajo");
      assert(!/Estado reportado distinto de la orden/.test(fila().textContent), "la fila avisó antes de vencer command_pending");
      assert(!/Sin respuesta/.test(manual().textContent), "la orden manual avisó antes de vencer command_pending");

      s.outputs.forEach((o) => { o.command_pending = false; });
      await until(() => /Estado reportado distinto de la orden/.test(fila().textContent) &&
        /Sin respuesta/.test(manual().textContent), "discrepancia y falta de respuesta al terminar la gracia");
    }, "estado", {devices});

    await conEstado((s) => {
      s.devices = {total: 1, new: 0, responding: 1, pending: [], silent: []};
      s.light = {...s.light, mode: "schedule", state: "unknown"};
      s.outputs = [{key: "pot/luz", on: false, observed: null, owner: "", manual: false, command_pending: true}];
    }, async (s) => {
      const aviso = () => $(".luz-aviso")?.textContent || "";
      await until(() => $(".luz-aviso"), "aviso de luces");
      assert(!/Luces sin confirmar|Luces sin respuesta/.test(aviso()), "el resumen avisó falta de respuesta durante command_pending");
      s.outputs[0].command_pending = false;
      await until(() => /Luces sin confirmar/.test(aviso()), "aviso de luces al terminar la gracia");
    }, "estado", {devices});
  } finally { STATE_MS = sondeo; }
});

await test("un fallo de red no muestra el texto técnico del navegador", async () => {
  const f0 = window.fetch, sondeo = STATE_MS;
  let fallar = false;
  STATE_MS = 80;
  window.fetch = (url, opts) => fallar && String(url).endsWith("/cp/api/state")
    ? Promise.reject(new TypeError("Failed to fetch")) : f0(url, opts);
  try {
    await abrir("estado");
    await until(() => $("#conexion").textContent.includes("Actualizado"), "primer estado");
    fallar = true;
    await until(() => $("#conexion").classList.contains("bad"), "corte del master");
    assert(!document.body.textContent.includes("Failed to fetch"), "se filtró el error técnico");
    assert(/Sin conexión con el master/.test($("#conexion").textContent), $("#conexion").textContent);
  } finally { window.fetch = f0; STATE_MS = sondeo; }
});
