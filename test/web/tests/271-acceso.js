  // El acceso con clave se lee al cargar la app (no sólo en Ajustes) y, si no se sabe, «Cambiar clave» se ve.
  const f271Settings = async (cuerpo, fn) => {
    const f0 = window.fetch;
    window.fetch = async (u, o) => {
      if (!String(u).endsWith("/cp/api/settings") || (o?.method && o.method !== "GET")) return f0(u, o);
      if (cuerpo === null) return new Response("{}", {status: 503, headers: {"Content-Type": "application/json"}});
      const r = await f0(u, o);
      const base = await r.json();
      delete base.web_password_enabled;
      return new Response(JSON.stringify({...base, ...cuerpo}), {status: 200, headers: {"Content-Type": "application/json"}});
    };
    try { await fn(); } finally { window.fetch = f0; accesoConClave = null; }
  };
  await test("acceso: la app lee si hay clave al cargar, sin pasar por Ajustes", () => f271Settings({web_password_enabled: false}, async () => {
    await abrir("riego", true);
    accesoConClave = null;
    await iniciarWeb();
    await until(() => accesoConClave === false, "la lectura del acceso al cargar");
  }));

  await test("acceso desconocido: el recorrido y Ajustes muestran «Cambiar clave»", async () => {
    const previo = localStorage.getItem(CLAVE_HITOS);
    try {
      localStorage.removeItem(CLAVE_HITOS);
      for (const cuerpo of [null, {}]) {
        await f271Settings(cuerpo, async () => {
          accesoConClave = null;
          await conEstado((s) => { s.room = "acceso-desconocido"; s.sensors = []; }, async () => {
            const usuario = await until(() => $("[data-arranque-identidad] [data-usuario-admin]"), "el usuario del recorrido");
            await new Promise((r) => setTimeout(r, 300));
            assert(!usuario.hidden, "el recorrido oculta «Cambiar clave» sin saber si hay clave (" + JSON.stringify(cuerpo) + ")");
          }, "estado", {devices: {devices: []}});
          if (cuerpo) {
            await abrir("ajustes", true);
            await until(() => $('[data-seccion-ajustes="cuarto"]'), "Ajustes");
            assert($("#app [data-usuario-admin]"), "Ajustes oculta «Cambiar clave» sin el dato del acceso");
          }
        });
      }
    } finally {
      if (previo === null) localStorage.removeItem(CLAVE_HITOS); else localStorage.setItem(CLAVE_HITOS, previo);
    }
  });

  // Atajos sigue el título de 221-acceso-compacto.js («sin equipos no hay Atajos»), haya o no controles.
  await test("estado compacto: sin equipos no hay Atajos aunque haya controles", async () => {
    const f271Ctl = (await get("state")).controllers || [];
    assert(f271Ctl.length, "el estado del arnés no trae controles");
    await pw2Cuarto({mod: (c9d) => { c9d.shortcuts.shortcuts = [{id: "noche", name: "Noche", actions: []}]; c9d.state.controllers = f271Ctl; }}, async () => {
      await abrir("estado", true);
      await until(() => $('[data-portada="notas"]'), "la portada");
      assert(!$('[data-portada="atajos"]'), "Atajos aparece sin equipos porque hay controles");
    });
  });
