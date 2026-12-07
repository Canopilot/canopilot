  const conRestauracionPendiente = async (probar) => {
    await abrir("ajustes");
    const card = tarjeta("Respaldo");
    const detalles = $("details.restaurar-respaldo", card);
    detalles.open = true;
    const entrada = $("input[type=file]", detalles);
    const elegir = botonTexto(detalles, "Elegir archivo");
    const restaurar = botonTexto(detalles, "Restaurar respaldo");
    const resumen = $(".resumen-respaldo", detalles);
    const nombre = $(".row [role=status]", detalles);
    const poner = (id) => {
      const datos = new DataTransfer();
      const respaldo = {format: "canopilot-config", version: 1, config: {room: {id}}};
      datos.items.add(new File([JSON.stringify(respaldo)], id + ".json", {type: "application/json"}));
      entrada.files = datos.files;
      entrada.dispatchEvent(new Event("change"));
    };
    poner("sala-a");
    await until(() => !restaurar.disabled, "la vista previa del respaldo");
    const fetchOriginal = window.fetch, pedidos = [];
    window.fetch = (url, opciones) => {
      if (url !== "/cp/api/backup" || opciones?.method !== "POST") return fetchOriginal(url, opciones);
      return new Promise((resolver) => {
        pedidos.push({id: JSON.parse(opciones.body).config.room.id,
          responder: (status, cuerpo) => resolver(new Response(JSON.stringify(cuerpo), {status}))});
      });
    };
    try {
      restaurar.click();
      const confirmar = async () => {
        $("button.danger", $("[data-confirmar]", detalles)).click();
        await Promise.resolve();
      };
      assert(pedidos.length === 0 && $("[data-confirmar]", detalles)?.textContent.includes("sala-a.json"), "el primer toque sólo pide confirmación e identifica el archivo");
      await probar({card, detalles, entrada, elegir, restaurar, resumen, nombre, poner, pedidos, confirmar});
    } finally {
      for (const pedido of pedidos) pedido.responder(503, {error: "Fin de la prueba"});
      window.fetch = fetchOriginal;
    }
  };

  await test("varios toques con la respuesta pendiente mandan un solo respaldo", () => conRestauracionPendiente(async ({restaurar, pedidos, confirmar}) => {
    await confirmar();
    restaurar.click();
    restaurar.click();
    assert(pedidos.length === 1, `se enviaron ${pedidos.length} restauraciones antes de recibir respuesta`);
    assert(restaurar.disabled && restaurar.textContent === "Restaurando…", "falta bloquear y mostrar Restaurando…");
    assert(pedidos[0].id === "sala-a", "se envió otro respaldo");
    pedidos[0].responder(200, {ok: true});
    await until(() => !restaurar.isConnected, "el redibujo después de restaurar");
  }));

  await test("la selección y la vista previa quedan ligadas al respaldo en curso", () => conRestauracionPendiente(async ({card, entrada, elegir, resumen, nombre, poner, pedidos, confirmar}) => {
    await confirmar();
    poner("sala-b");  // Simula un evento de selección que llega durante el POST.
    assert(nombre.textContent === "sala-a.json", "el nombre cambió mientras se restauraba sala-a");
    assert(entrada.disabled && elegir.disabled, "queda habilitada la selección de otro archivo");
    assert(resumen.textContent.includes("sala-a") && !resumen.hidden, "se perdió la vista previa del archivo enviado");
    assert($("a[href='/cp/api/backup'][download]", resumen), "se perdió la descarga de la configuración actual");
    pedidos[0].responder(503, {error: "No se pudo guardar sala-a"});
    await until(() => $(".error-guardar", card)?.textContent.includes("No se pudo guardar sala-a"), "el error de sala-a");
    assert(!elegir.disabled && !entrada.disabled, "no se puede elegir otro archivo después del error");
    poner("sala-c");
    await until(() => resumen.textContent.includes("sala-c"), "la vista previa del nuevo archivo");
    assert(!$(".error-guardar", card), "quedó el error del respaldo anterior junto al nuevo");
  }));

  await test("un error permite volver a confirmar el mismo respaldo", () => conRestauracionPendiente(async ({card, restaurar, resumen, pedidos, confirmar}) => {
    await confirmar();
    pedidos[0].responder(503, {error: "No se pudo guardar sala-a"});
    await until(() => $(".error-guardar", card)?.textContent.includes("No se pudo guardar sala-a"), "el error al restaurar");
    assert(!restaurar.disabled && restaurar.textContent === "Restaurar respaldo", "no volvió la acción de restaurar");
    assert(resumen.textContent.includes("sala-a"), "se perdió el archivo para el reintento");
    restaurar.click();
    assert(pedidos.length === 1, "hubo un reintento sin nueva confirmación");
    await confirmar();
    assert(pedidos.length === 2 && pedidos[1].id === "sala-a", "el reintento no envió una sola vez el mismo respaldo");
    assert(!$(".error-guardar", card), "quedó el error anterior durante el reintento");
    pedidos[1].responder(200, {ok: true});
    await until(() => !restaurar.isConnected, "el redibujo después del reintento");
  }));

  await test("Respaldo explica las órdenes de apagado y de quién depende confirmar el estado", async () => {
    await abrir("ajustes");
    const texto = tarjeta("Respaldo").textContent.replace(/\s+/g, " ");
    assert(texto.includes("el master envía órdenes de apagado a las salidas de la configuración actual antes de cargar la nueva"), "falta decir que el master envía órdenes antes de aplicar la configuración");
    assert(texto.includes("La confirmación del estado de las salidas depende de los equipos"), "falta decir de quién depende la confirmación de estado");
  });

  await test("plegar o cancelar obliga a confirmar el respaldo de nuevo", () => conRestauracionPendiente(async ({detalles, restaurar, pedidos}) => {
    detalles.open = false;
    await until(() => !$("[data-confirmar]", detalles), "el cierre de la confirmación");
    detalles.open = true;
    restaurar.click();
    const panel = $("[data-confirmar]", detalles);
    assert(panel && pedidos.length === 0, "al reabrir se restauró sin una confirmación nueva");
    botonTexto(panel, "Cancelar").click();
    assert(!$("[data-confirmar]", detalles) && pedidos.length === 0, "cancelar dejó una restauración pendiente");
  }));
