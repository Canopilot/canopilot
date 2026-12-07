// Riego ml enlaza la calibración desde el selector de unidad; la tarea manual en curso deja Deshacer en su fila, y el botón manda la restauración.
// Los fixtures
// asumen una zona de riego con un select de unidad que tiene la opción «ml», y una salida binaria en el estado.

await test("riego: sin caudal, «Calibrar» junto al motivo de ml lleva a la calibración de la zona", () => conRiego(async () => {
  await abrir("riego", true);
  const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
  await escribir($("[data-zona-riego]", ahora), 1);
  assert($('option[value="ml"]', ahora)?.disabled, "el fixture tendría que dejar ml deshabilitado (zona sin caudal)");
  const calibrar = await until(() => { const b = $("[data-calibrar]", ahora); return b && !b.hidden ? b : null; }, "el botón «Calibrar» junto al motivo de ml");
  assert(calibrar.tagName === "BUTTON", "«Calibrar» no es un botón: " + calibrar.tagName);
  // Una cantidad negativa no aparece en el botón («Regar -3 min»).
  const cantidad = $('input[type="number"]', ahora);
  cantidad.value = "-3"; cantidad.dispatchEvent(new Event("input"));
  assert(!$$("button", ahora).some((x) => x.textContent.includes("-3")), "un botón muestra la cantidad negativa");
  cantidad.value = "1"; cantidad.dispatchEvent(new Event("input"));
  await clic(calibrar);
  assert(location.hash.includes("parte=calibracion"), "el botón no lleva a la calibración: " + location.hash);
  const bloque = await until(() => $('[data-parte="calibracion"]'), "el bloque de calibración");
  await until(() => visible($("input", bloque)) && document.activeElement === $("input", bloque), "el campo de calibración visible y enfocado en Instalación");
}));

await test("tareas: la tarea manual en curso deja Deshacer en su fila, y el botón restaura el control", async () => {
  const fx = JSON.parse(JSON.stringify(await get("state")));
  const output = fx.outputs.find((o) => !o.climate && !o.co2 && o.key !== "potencia/aire");
  assert(output, "el fixture no publica una salida binaria para la tarea");
  const f0 = window.fetch, tasks = [{id: "t1", name: "Ventilar", path: "manual", body: {output: output.key, on: true, minutes: 10}}];
  const llamadas = [];
  window.fetch = (u, o = {}) => {
    const url = String(u);
    if (url.endsWith("/cp/api/state")) return Promise.resolve(new Response(JSON.stringify(fx)));
    if (url.endsWith("/cp/api/tasks") && !o.method) return Promise.resolve(new Response(JSON.stringify({tasks})));
    if (url.includes("/cp/api/") && o.method === "POST") {
      const ruta = url.split("/cp/api/")[1];
      llamadas.push(ruta);
      if (ruta === "tasks/run") {
        const pedido = JSON.parse(o.body);
        output.manual = true;
        output.owner = "manual";
        output.manual_cmd = {on: pedido.task.body.on};
        output.manual_remaining_s = pedido.task.body.minutes * 60;
      }
      if (ruta === "auto") { output.manual = false; output.owner = "base"; output.manual_cmd = null; output.manual_remaining_s = null; }
      return Promise.resolve(new Response('{"ok":true}'));
    }
    return f0(u, o);
  };
  try {
    await abrir("control/tareas");
    const fila = await until(() => $('[data-task-id="t1"]'), "la fila de la tarea guardada");
    await clic($$("button", fila).find((b) => b.textContent === "Ejecutar una vez"));
    await sleep(800);
    const toasts = () => $$(".toast").map((t) => t.textContent).join(" | ");
    assert(llamadas.includes("tasks/run"), "no pidió tasks/run: " + llamadas.join(",") + " · toasts: " + toasts());
    const deshacer = await until(() => $('[data-task-id="t1"] [data-deshacer-tarea]'), "Deshacer en la fila mientras la tarea corre");
    assert(deshacer.tagName === "BUTTON" && deshacer.textContent === "Deshacer", "la fila no ofrece un botón Deshacer");
    await clic(deshacer);
    await until(() => llamadas.includes("auto"), "la restauración del control anterior");
    await until(() => !$('[data-task-id="t1"] [data-deshacer-tarea]'), "el Deshacer de la fila desaparece tras usarlo");
  } finally {
    window.fetch = f0;
    await abrir("estado");
  }
});

await test("el puerto de Shelly y Tasmota se dice como salida, y el botón del aviso dice adónde lleva", async () => {
  assert(puertoVisible("switch:0") === L("Salida ", "Output ") + "1", "switch:0 → " + puertoVisible("switch:0"));
  assert(puertoVisible("POWER2") === L("Salida ", "Output ") + "2", "POWER2 → " + puertoVisible("POWER2"));
  assert(puertoVisible("POWER") === L("Salida ", "Output ") + "1", "POWER → " + puertoVisible("POWER"));
  assert(puertoVisible("Salida 6") === "Salida 6", "un puerto propio no cambia");
  const equipo = causaAviso({key: "sin-senal:clima1"}, []);
  assert(equipo?.textContent === L("Ver el equipo", "See the device"), "sin señal: " + equipo?.textContent);
  const ajuste = causaAviso({key: "co2-alto"}, []);
  assert(ajuste?.textContent === L("Ver el ajuste", "See the setting"), "co2 alto: " + ajuste?.textContent);
});

await test("salida de un equipo sin respuesta dice el último reporte; los avisos van en 24 h", async () => {
  const chip = chipSalidaSinContacto({key: "potencia1/luz", on: true, observed: true, last_reported: {on: true, on_age_s: 90}});
  assert(chip.textContent.startsWith(L("Sin respuesta", "No response")), "sin respuesta: " + chip.textContent);
  assert(chip.textContent.includes(L("Último reporte: ", "Last report: ")), "último reporte: " + chip.textContent);
  const tarde = new Date(2026, 10, 26, 15, 30).getTime() / 1000;
  if (IDIOMA !== "en") assert(fechaAviso({epoch: tarde}).includes("15:30"), "hora del aviso en 12 h: " + fechaAviso({epoch: tarde}));
});

await test("con un equipo sin respuesta y sin su aviso todavía, Avisos lo dice en vez de «Sin avisos activos»", async () => {
  const card = avisosCard({active: [], history: []}, [], [{id: "potencia1", silent: true}, {id: "clima1", silent: false}]);
  const linea = $("[data-avisos-esperando]", card);
  assert(linea?.textContent.startsWith("potencia1"), "falta la línea del equipo caído: " + card.textContent);
  assert(!$(".empty", card), "sigue diciendo sin avisos: " + card.textContent);
  const conAviso = avisosCard({active: [{key: "sin-senal:potencia1", text: "potencia1 sin señal", epoch: 1}], history: []}, [], [{id: "potencia1", silent: true}]);
  assert(!$("[data-avisos-esperando]", conAviso), "con el aviso ya activo no hace falta la línea");
});

await test("los nombres de fábrica se traducen en inglés y un nombre propio no cambia", async () => {
  const esperado = IDIOMA === "en" ? "Light leak" : "Fuga de luz";
  assert(nombreFabrica("Fuga de luz") === esperado, "Fuga de luz → " + nombreFabrica("Fuga de luz"));
  assert(nombreFabrica("Mi regla") === "Mi regla", "un nombre propio cambió");
});
