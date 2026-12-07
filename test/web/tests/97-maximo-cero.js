await test("riego zonas: con máximo 0 ofrece 120 s en el único editor", () => conRiego(async (fx) => {
  fx.leer = async (path) => (path === "irrigation/programs"
    ? fx.json({zones: [{zone: 1, enabled: true, unit: "s", flow_ml_min: 40, prime_s: 0, blocks: [{count: 4, amount: 120, start_min: 120, every_min: 120}]}]})
    : null);
  fx.data.state.irrigation = {today: [], next: []};
  fx.data.devices.devices[0].settings = [zonaMax(0)];
  await abrir("riego-config", true);
  const aviso = await until(() => $('[data-riego="zonas"] [data-aviso-max]'), "el aviso de máximo de la zona");
  assert(/no riega/.test(aviso.textContent) && !$("input", aviso), "la tarjeta tiene que mostrar el valor actual en lectura");
  await clic($("a", aviso));
  const campo = await until(() => $("#app [data-campo='zona_max_abierta']"), "único editor del máximo");
  assert(campo.value === "120" && $$("#app [data-campo='zona_max_abierta']").length === 1, "no aparece la sugerencia en un solo editor");
  assert(!fx.llamadas.some((l) => l.path === "devices/setting"), "el máximo sugerido se aplicó sin Guardar");
  $("button", campo.closest(".sub")).click();
  const guardado = await until(() => fx.llamadas.find((l) => l.path === "devices/setting"), "el guardado del máximo por devices/setting");
  assert(guardado.body.entity === "zona_max_abierta" && guardado.body.value === 120 && guardado.body.device === "riego",
    "guardó otra cosa: " + JSON.stringify(guardado.body));
  assert($("button", campo.closest(".sub")).textContent !== "Guardado", "confirmó antes del reporte del equipo");
  fx.data.devices.devices[0].settings = [zonaMax(120)];
  await until(() => $("button", campo.closest(".sub"))?.textContent === "Guardado", "confirmación Guardado en el editor del máximo");
  assert(/se comparte entre todas las zonas/.test(campo.closest(".sub").textContent), "el editor no explica el alcance compartido");
}));
