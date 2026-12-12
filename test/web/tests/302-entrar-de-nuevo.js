  // Visto en una VM con Windows: después de cambiar la clave, cada sondeo abría el cuadro de usuario y clave del
  // navegador y el corte de API_MS lo cerraba a los 10 s; desde el celular no se llegaba a escribirla. La web deja de
  // consultar y entra recargando la página, una vez.
  const f302Pedidos = (responder) => {
    const f0 = window.fetch, pedidos = [];
    window.fetch = (u, o) => {
      const ruta = new URL(String(u), location.origin).pathname;
      if (!ruta.startsWith("/cp/api/")) return f0(u, o);
      pedidos.push((o?.method || "GET") + " " + ruta);
      return responder(ruta, o) || f0(u, o);
    };
    return {pedidos, restaurar: () => { window.fetch = f0; }};
  };
  const f302Json = (cuerpo, status = 200) => Promise.resolve(new Response(JSON.stringify(cuerpo), {status, headers: {"Content-Type": "application/json"}}));
  const f302Salir = (red) => {
    red?.restaurar();
    recargarParaEntrar = recargaDeArnes;
    sinSesion = false;
    pintarSinSesion();
  };

  await test("clave nueva: al guardarla no sale ningún pedido más y la página se recarga una vez", async () => {
    let red = null;
    try {
      await abrir("ajustes");
      const seccion = await until(() => $('[data-seccion-ajustes="acceso"]'), "la sección Acceso");
      const activo = $('[data-campo="web_password_enabled"]', seccion);
      if (!activo.checked) await clic(activo);
      await escribir($('[data-campo="web_password"]', seccion), "clave-302");
      await escribir($('[data-campo="web_password_repite"]', seccion), "clave-302");
      let recargas = 0, pedidosAlRecargar = -1, sinGuardar = null;
      // Se recarga sin reponer la sesión: lo que siga es lo que vería la página hasta que el navegador navega.
      recargarParaEntrar = () => { recargas++; pedidosAlRecargar = red.pedidos.length; sinGuardar = !!pendiente?.(); };
      red = f302Pedidos((ruta, o) => ruta === "/cp/api/settings" && o?.method === "POST" ? f302Json({ok: true}) : null);
      await clic(await until(guardarPantalla, "el botón Guardar cambios"));
      await until(() => recargas === 1, "la recarga para entrar con la clave nueva");
      assert(red.pedidos.at(-1) === "POST /cp/api/settings", "el último pedido antes de recargar no fue el de la clave: " + red.pedidos.join(", "));
      assert(sinGuardar === false, "al recargar quedaban cambios sin guardar: el navegador preguntaría antes de salir");
      const error = await api("state").then(() => null, (e) => e);
      assert(error?.status === 401, "un sondeo después de la clave nueva no se cortó: " + (error?.message || "respondió"));
      await sleep(STATE_MS + 500);
      assert(red.pedidos.length === pedidosAlRecargar, "salieron pedidos con la clave vieja: " + red.pedidos.slice(pedidosAlRecargar).join(", "));
      assert(recargas === 1, "recargó " + recargas + " veces");
    } finally { f302Salir(red); }
  });

  await test("un 401: los sondeos paran y «Entrar de nuevo» recarga la página", async () => {
    let red = null;
    try {
      await abrir("estado");
      let recargas = 0;
      recargarParaEntrar = () => { recargas++; };
      red = f302Pedidos(() => f302Json({ok: false, error: "falta la contraseña"}, 401));
      const aviso = await until(() => visible($("#sin-sesion")) && $("#sin-sesion"), "el aviso de entrar de nuevo", STATE_MS * 3);
      assert(aviso.textContent.includes("El master pide usuario y clave."), "texto del aviso: " + aviso.textContent);
      const pedidos = red.pedidos.length;
      await sleep(STATE_MS * 2 + 500);
      assert(red.pedidos.length === pedidos, "siguió consultando después del 401: " + red.pedidos.slice(pedidos).join(", "));
      await clic($$("button", aviso).find((b) => b.textContent === "Entrar de nuevo"));
      assert(recargas === 1, "«Entrar de nuevo» no recargó");
    } finally { f302Salir(red); }
    assert($("#sin-sesion").hidden, "el aviso quedó después de entrar");
  });
