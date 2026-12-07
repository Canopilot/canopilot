// Con un campo enfocado no se rehacen los inputs, pero el chip, el tiempo y el aviso de equipo mudo sí.
await test("riego: con el foco en un campo se actualizan el chip, el tiempo y el aviso", async () => {
  const ms0 = STATE_MS;
  STATE_MS = 400;
  try {
    await conEstado((fx) => {
      fx.devices = {silent: []};
      fx.irrigation = {...(fx.irrigation || {}), running: true, zone: 1, stage: "pumping", remaining_s: 100, minutes: 2, queue: []};
      fx.outputs = [{key: "riego/zona1", on: true, observed: true, manual: false}];
    }, async (fx) => {
      const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta");
      const input = $("input", ahora);
      assert(input, "falta un campo");
      input.focus();
      const escrito = input.value;
      fx.irrigation.stage = "valve_closed";
      fx.irrigation.remaining_s = 15;
      fx.devices.silent = ["riego"];
      await until(() => ($("[data-tiempo-riego]") || {}).textContent && $("[data-tiempo-riego]").textContent.includes("15"), "el tiempo nuevo", 4000);
      assert($("[data-chip-riego]").textContent.includes("Cerrando"), "el chip no cambio: " + $("[data-chip-riego]").textContent);
      assert(document.activeElement === input, "perdio el foco");
      assert(input.value === escrito, "rehicieron el campo: " + input.value);
      const mudo = $("[data-aviso-mudo]");
      assert(mudo && !mudo.hidden && /sin respuesta/.test(mudo.title), "no aviso el equipo mudo: " + (mudo && mudo.title));
    }, "riego", {devices: {devices: [{id: "riego", driver: "esphome", status: "ok", settings: [], last_seen_age_s: 2,
      links: [{key: "riego/zona1", role: "zona1", entity: "switch/Zona 1"}]}]}});
  } finally { STATE_MS = ms0; }
});
