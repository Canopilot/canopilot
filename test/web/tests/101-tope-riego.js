// Con la preparación de la zona a la vista el tope se dice ahí («Máximo: 3 min»), no también bajo la
// cantidad. La preparación se simula coherente con el equipo.
await test("riego: Cantidad no ofrece más que el máximo de la válvula", () => conRiego(async (fx) => {
  fx.data.devices.devices[0].settings = [zonaMax(180)];
  fx.data["irrigation/zones"] = {pump: "riego/bomba", pressure_switch: false,
    zones: [{zone: 1, valve: "riego/zona1", device: "riego", max_s: 180, flow_ml_min: 0, missing: [], ready: true}]};
  await abrir("riego", true);
  const ahora = await until(() => $('[data-riego="ahora"]'), "riego manual");
  ahora.open = true;
  const zona = $("[data-zona-riego]", ahora);
  zona.value = "1";
  zona.dispatchEvent(new Event("change", {bubbles: true}));
  const cant = $("input[type=number]", ahora);
  const tope = await until(() => $('[data-prep="maximo"]', ahora), "el máximo en la preparación");
  assert(Number(cant.max) === 3 && /Máximo: 3\s?min/.test(tope.textContent), "no informa o no aplica el tope de 3 minutos");
  cant.value = "4";
  cant.dispatchEvent(new Event("input", {bubbles: true}));
  assert($("button.regar-ya", ahora).disabled, "se ofrece regar cuatro minutos con máximo de tres");
  cant.value = "3";
  cant.dispatchEvent(new Event("input", {bubbles: true}));
  assert(!$("button.regar-ya", ahora).disabled, "se bloqueó una cantidad dentro del máximo");
}));
