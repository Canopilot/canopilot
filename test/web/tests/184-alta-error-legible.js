await test("el alta traduce el error crudo origen a una frase con qué hacer", async () => {
  await abrir("dispositivos", true);
  const alta = $("details.alta-editor");
  alta.open = true;
  await escribir(campo(alta, "IP"), "192.0.2.75");
  const f0 = window.fetch;
  window.fetch = (u, o) => {
    if (String(u).endsWith("/cp/api/devices/probe") && o && o.method === "POST")
      return Promise.resolve(new Response(JSON.stringify({ok: false, error: "origen"}), {status: 403, headers: {"Content-Type": "application/json"}}));
    return f0(u, o);
  };
  try {
    await clic($$("button", alta).find((b) => b.textContent === "Agregar"));
    const caja = await until(() => $(".error-guardar") || $("[data-alta-estado]:not([hidden])", alta) || $$(".toast").find((t) => /origen|master|página|direcci/.test(t.textContent)), "el aviso del alta");
    const texto = caja.textContent;
    assert(!/^origen$/.test(texto.trim()) && !texto.trim().startsWith("origen"), "siguió en crudo: " + texto);
    assert(/direcci|página|master/i.test(texto), "no dice qué hacer: " + texto);
  } finally { window.fetch = f0; }
});
