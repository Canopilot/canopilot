// El aire ya no es función de un ambiente: lo maneja la página Aire. Al pasar de VPD a temperatura la salida no pasa al aire y Aire no se ofrece. El extractor con sentido elegido se guarda en 06-control.

const mirarHR = (hr, x) => { const variable = campo(hr, "Mira"); variable.value = x; variable.dispatchEvent(new Event("change")); };

await test("aire: al pasar de VPD a temperatura la salida no pasa al aire ni se ofrece Aire", async () => {
  const antes = await get("controllers");
  try {
    await abrir("controladores");
    const hr = control("hr");
    const salida = $$(".sub", hr).find((s) => campo(s, "Función"));
    const rol = campo(salida, "Función");
    mirarHR(hr, "vpd");
    mirarHR(hr, "temp");
    assert(rol.value !== "aire" && rol.value !== "", "la función pasó al aire o quedó vacía: " + rol.value);
    assert(![...rol.options].some((o) => o.value === "aire"), "el ambiente ofrece Aire");
  } finally { await post("controllers", antes); }
});
