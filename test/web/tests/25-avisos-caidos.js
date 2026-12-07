await test("avisos: si el primer pedido falla, dice que no están disponibles", async () => {
  const f0 = window.fetch;
  window.fetch = (u, o) => String(u).endsWith("/cp/api/alerts")
    ? Promise.resolve(new Response(JSON.stringify({error: "no"}), {status: 500, headers: {"Content-Type": "application/json"}}))
    : f0(u, o);
  try {
    await abrir("estado", true);
    const vacio = await until(() => $(".avisos .empty"), "el texto de avisos");
    assert(vacio.textContent === "Avisos no disponibles.", "dijo: " + vacio.textContent);
  } finally { window.fetch = f0; }
});

await test("avisos: una lista vacía de verdad sigue diciendo que no hay activos", async () => {
  const f0 = window.fetch;
  window.fetch = (u, o) => String(u).endsWith("/cp/api/alerts")
    ? Promise.resolve(new Response(JSON.stringify({active: [], history: []}), {status: 200, headers: {"Content-Type": "application/json"}}))
    : f0(u, o);
  try {
    await abrir("estado", true);
    const vacio = await until(() => $(".avisos .empty"), "el vacío");
    assert(vacio.textContent === "Sin avisos activos.", "dijo: " + vacio.textContent);
  } finally { window.fetch = f0; }
});
