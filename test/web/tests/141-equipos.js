// El traslado por defecto y la IP dentro de Conexión.
await test("al volver a sumar en la misma IP, el traslado viene en Trasladar", () => {
  const d = {id: "nuevo", name: "nuevo", host: "192.0.2.1", port: 6053, driver: "esphome", status: "new", kind: "clima", user: "", auth: false,
    seen: ["sensor/Temperatura"], units: {"sensor/Temperatura": "C"}, links: [], settings: [],
    replace_references: [{id: "viejo", label: "Clima anterior", links: [{entity: "sensor/Temperatura", key: "viejo/temp"}]}]};
  const card = deviceCard(d, {prime_s: []}, () => {}, null), offer = $("[data-oferta-repuesto]", card), select = $("[data-repuesto-referencias]", card);
  assert(!offer.hidden, "la oferta de traslado tiene que estar visible");
  assert(select.value === "viejo", "el traslado no viene elegido por defecto: valor «" + select.value + "»");
  assert(/^Trasladar/.test(select.selectedOptions[0]?.textContent || ""), "la opción elegida no dice Trasladar: «" + select.selectedOptions[0]?.textContent + "»");
});

await test("la IP queda en Conexión y el último contacto sigue en la fila cerrada", () => {
  const d = {id: "c1", name: "c1", host: "127.0.0.1", port: 9562, driver: "esphome", status: "confirmed", kind: "clima", user: "", auth: false,
    last_seen_age_s: 0, silent: false, seen: [], units: {}, links: [], settings: []};
  const card = deviceCard(d, {prime_s: []}, () => {}, null), ruta = $("[data-equipo-ruta]", card);
  assert(ruta, "la tarjeta no muestra la IP");
  const resumen = $("summary", card).textContent;
  assert(ruta.closest(".conexion-equipo") && ruta.textContent === "127.0.0.1:9562", "falta IP y puerto en Conexión");
  assert(/hace 0 s/.test(resumen) && !resumen.includes(ruta.textContent), "el resumen debe mostrar el contacto y dejar la IP en Conexión");
});
