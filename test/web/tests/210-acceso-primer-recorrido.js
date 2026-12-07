// «Usuario: admin · Cambiar clave» sólo con el acceso habilitado; este recorrido lo habilita.
await test("acceso recorrido: nombre opcional abre el formulario existente y se puede saltar", async () => {
  const previo = localStorage.getItem(CLAVE_HITOS), fetchPrevio = window.fetch;
  accesoConClave = null;
  window.fetch = async (u, o) => {
    const r = await fetchPrevio(u, o);
    if (!String(u).endsWith("/cp/api/settings") || (o?.method && o.method !== "GET")) return r;
    return new Response(JSON.stringify({...await r.json(), web_password_enabled: true}), {status: 200, headers: {"Content-Type": "application/json"}});
  };
  try {
    localStorage.removeItem(CLAVE_HITOS);
    await conEstado((s) => { s.room = "recorrido-acceso"; s.sensors = []; }, async () => {
      const panel = await until(() => $('[data-arranque-identidad]'), "el nombre opcional del primer recorrido");
      assert(panel.textContent.includes("admin"), "el recorrido no muestra el usuario admin");
      assert(panel.querySelector('a[href="#ajustes/acceso"]'), "falta acceso directo al cambio de clave");
      const nombre = panel.querySelector('a[href="#ajustes/cuarto/id"]');
      assert(nombre, "falta el acceso al nombre del cuarto");
      await clic(nombre);
      await until(() => $('[data-seccion-ajustes="cuarto"]')?.open && document.activeElement === $('[data-seccion-ajustes="cuarto"] input'), "el formulario Cuarto abierto y con foco");
      await abrir("estado");
      const salto = await until(() => $('[data-arranque-nombre] button'), "Ahora no");
      await clic(salto);
      assert(!$('[data-arranque-nombre]'), "Ahora no no oculta el paso opcional");
      assert(document.activeElement === $('[data-arranque-identidad] a[href="#ajustes/acceso"]'), "el foco no quedó en Cambiar clave");
      await abrir("estado");
      assert(!$('[data-arranque-nombre]'), "el nombre opcional reaparece tras saltarlo");
      assert($('[data-arranque-paso]'), "saltar el nombre ocultó el recorrido de Clima");
    }, "estado", {devices: {devices: []}});
  } finally {
    window.fetch = fetchPrevio;
    accesoConClave = null;
    if (previo === null) localStorage.removeItem(CLAVE_HITOS); else localStorage.setItem(CLAVE_HITOS, previo);
  }
});

await test("acceso directo: admin visible y explica cuándo vuelve a pedir la clave", async () => {
  await abrir("ajustes/acceso");
  const seccion = await until(() => $('[data-seccion-ajustes="acceso"]'), "Acceso");
  assert(seccion.open, "el enlace directo dejó Acceso cerrado");
  assert(seccion.textContent.includes("admin"), "Acceso no muestra admin");
  assert(/al cambiarla|Al cambiarla/.test(seccion.textContent) && /navegador/.test(seccion.textContent), "falta explicar el nuevo desafío del navegador");
});

await test("acceso recorrido: guardar el nombre del cuarto retira la propuesta del primer recorrido", async () => {
  const previo = localStorage.getItem(CLAVE_HITOS);
  const fetchPrevio = window.fetch;
  window.fetch = (u, o) => o?.method === "POST" && String(u).endsWith("/cp/api/room")
    ? Promise.resolve(new Response(JSON.stringify({ok: true}), {status: 200, headers: {"Content-Type": "application/json"}}))
    : fetchPrevio(u, o);
  try {
    localStorage.setItem(CLAVE_HITOS, "{}");
    await abrir("ajustes");
    await escribir(campo($("#app"), "Nombre"), "recorrido-nombre-210");
    await clic($$("button", $(".barra-guardar")).find((b) => b.textContent === "Guardar cambios"));
    await until(() => hitosArranque()["recorrido-nombre-210"]?.nombre === true, "el nombre guardado no quedó anotado en el recorrido");
  } finally {
    window.fetch = fetchPrevio;
    if (previo === null) localStorage.removeItem(CLAVE_HITOS); else localStorage.setItem(CLAVE_HITOS, previo);
  }
});
