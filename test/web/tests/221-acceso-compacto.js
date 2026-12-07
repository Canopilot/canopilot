  // Con el acceso deshabilitado no hay usuario ni clave que mostrar; sin equipos, un atajo no tiene qué mover.
  await test("acceso deshabilitado: Ajustes y el primer recorrido no muestran «Usuario: admin · Cambiar clave»", async () => {
    await conDiseno(async () => {
      await abrir("ajustes", true);
      await until(() => $('[data-seccion-ajustes="cuarto"]') || $("#app .lista"), "Ajustes");
      assert(!/Usuario: admin/.test($("#app").textContent), "Ajustes muestra el usuario con el acceso deshabilitado");
    });
    accesoConClave = null;
    await pw2Cuarto({mod: (c9d) => { c9d.settings = {web_password_enabled: false}; }}, async () => {
      await abrir("estado", true);
      const c9Id = await until(() => $("[data-arranque-identidad]"), "la identidad del primer recorrido");
      await until(() => accesoConClave === false, "la lectura del acceso");
      assert(!/Usuario: admin/.test(pw2Texto(c9Id)), "el recorrido muestra admin con el acceso deshabilitado: " + pw2Texto(c9Id));
    });
    accesoConClave = null;
    await pw2Cuarto({mod: (c9d) => { c9d.settings = {web_password_enabled: true}; }}, async () => {
      await abrir("estado", true);
      const c9Id = await until(() => $("[data-arranque-identidad]"), "la identidad del primer recorrido");
      await until(() => /Usuario: admin · Cambiar clave/.test(pw2Texto(c9Id)), "admin con el acceso habilitado");
    });
    accesoConClave = null;
  });

  await test("estado compacto: sin equipos no hay Atajos; con un equipo vuelven", async () => {
    const c9Atajo = {id: "noche", name: "Noche", actions: []};
    await pw2Cuarto({mod: (c9d) => { c9d.shortcuts.shortcuts = [c9Atajo]; }}, async () => {
      await abrir("estado", true);
      await until(() => $('[data-portada="notas"]'), "la portada compacta");
      assert(!$('[data-portada="atajos"]'), "Atajos sigue en la portada sin equipos");
    });
    await pw2Cuarto({mod: (c9d) => { c9d.shortcuts.shortcuts = [c9Atajo]; c9d.devices.devices = [pw2Potencia()]; }}, async () => {
      await abrir("estado", true);
      await until(() => $('[data-portada="atajos"]'), "Atajos con un equipo");
    });
  });
