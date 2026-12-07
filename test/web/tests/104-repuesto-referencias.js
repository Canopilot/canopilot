await test("ofrecer traslado optativo al registrar repuesto", async () => {
  const d = {id: "nuevo", name: "nuevo", host: "192.0.2.1", port: 6053, driver: "esphome", status: "new", kind: "clima", user: "", auth: false,
    seen: ["sensor/Temperatura"], units: {"sensor/Temperatura": "C"}, links: [], settings: [],
    replace_references: [{id: "viejo", label: "Clima anterior", links: [{entity: "sensor/Temperatura", key: "viejo/temp"}]}]};
  const card = deviceCard(d, {prime_s: []}, () => {}, null), offer = $("[data-oferta-repuesto]", card), select = $("[data-repuesto-referencias]", card);
  assert(!offer.hidden && select.value === "viejo", "el traslado viene elegido por defecto");
  select.value = "";
  const f0 = window.fetch, requests = [];
  window.fetch = (u, o) => String(u).endsWith("/cp/api/devices/confirm") && o?.method === "POST"
    ? (requests.push(JSON.parse(o.body)), Promise.resolve(new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}}))) : f0(u, o);
  try {
    select.value = "viejo";
    $$("button", card).find((b) => /^(Dar de alta|Registrar)/.test(b.textContent)).click();
    await until(() => requests.length === 1, "confirmacion del repuesto");
    assert(requests[0].replace_references === "viejo", "no envio la opcion elegida");
    card._aceptar({...d, status: "confirmed"}, {state: {sensors: [], outputs: []}, controllers: [], rules: [], keys: [], virtuals: []});
    assert(offer.hidden, "la oferta sigue visible tras confirmar");
  } finally { window.fetch = f0; pendiente = null; }
});
