// con Ambiente abierto, el próximo /state muestra la pérdida y la vuelta de la fuente,
// y el cambio de fase o de franja. No pisa un borrador, el foco ni una tarjeta abierta.
// Una respuesta que salió antes y llega después no vuelve atrás.

  function ux07Sala() {
    const hr = {id: "hr", name: "Humedad", variable: "rh", enabled: true, band: 5,
      source: {op: "single", points: ["clima"]}, targets: [],
      outputs: [{role: "deshumidificador", direction: "lowers"}], pulse_s: 5, wait_s: 120};
    const temp = {id: "temp", name: "Temperatura", variable: "temp", enabled: true, band: 2,
      source: {op: "single", points: ["clima"]}, targets: [],
      outputs: [{role: "aire", direction: "lowers"}], pulse_s: 5, wait_s: 120};
    const gas = {id: "gas", name: "Gas", variable: "co2", enabled: true, band: 100, co2_night: false,
      source: {op: "single", points: ["clima"]},
      targets: [{phase: "prueba", day: 1000, night: 800}, {phase: "flora", day: 1100, night: 900}],
      outputs: [{role: "co2_valvula", direction: "raises"}], pulse_s: 5, wait_s: 120};
    const fases = {active: "prueba",
      today: {name: "prueba", day: {rh: 60, temp: 24}, night: {rh: 40, temp: 18}},
      phases: [
        {name: "prueba", day: {rh: 60, temp: 24}, night: {rh: 40, temp: 18}},
        {name: "flora", day: {rh: 70, temp: 26}, night: {rh: 50, temp: 20}}]};
    const vivo = (id, variable, target) => ({id, variable, active: true, why: "in_band", no_data: false, value: target, target});
    const enBanda = () => [vivo("hr", "rh", 60), vivo("temp", "temp", 24), vivo("gas", "co2", 1000)];
    const sinHr = () => [{id: "hr", variable: "rh", active: false, why: "no_data", no_data: true, value: null, target: 60}, vivo("temp", "temp", 24), vivo("gas", "co2", 1000)];
    const mod = (fx) => { fx.phase = "prueba"; fx.light = {...(fx.light || {}), state: "on"}; fx.controllers = enBanda(); };
    return {hr, temp, gas, fases, enBanda, sinHr, mod, override: {controllers: {controllers: [hr, temp, gas]}, phases: fases}};
  }
  const ux07Chip = (id) => $(`[data-control="${id}"] .estado-control`);
  const ux07Marca = (id) => $(`[data-control="${id}"] .control-titulo > .marca-problema`);
  const ux07Origen = (id) => $(`[data-control="${id}"] .objetivo-origen`)?.textContent || "";
  const ux07Frase = (id) => $(`[data-control="${id}"] .frase-banda`)?.textContent || "";
  const ux07Obj = (id) => campo($(`[data-control="${id}"]`), "Objetivo");
  const ux07Celda = (id, fase, cuando) => {
    // el marcador «Falta» va dentro de .targets-fase oculto; el nombre de la fase es el primer nodo.
    const fila = $$(".targets-fila", $(`[data-control="${id}"]`)).find((f) => $(".targets-fase", f)?.firstChild?.textContent === fase);
    const inputs = fila ? $$("input", fila) : [];
    return cuando === "night" ? inputs[1] : inputs[0];
  };
  // El refresco de Ambiente es de 5 s. Acá corre a 25 ms, igual que la carrera de los manuales.
  async function ux07ConReloj(correr) {
    const si = window.setInterval;
    window.setInterval = (cb, ms, ...args) => si(cb, ms === 5000 ? 25 : ms, ...args);
    try { return await correr(); }
    finally { window.setInterval = si; clearInterval(timer); timer = null; }
  }
  const ux07Caido = (id) => {
    const chip = ux07Chip(id), marca = ux07Marca(id);
    return chip?.textContent === "Sin lectura" && chip.classList.contains("warn") && marca && !marca.hidden && marca.getAttribute("aria-label") === "Sin lectura del sensor: no regula";
  };
  // Con las luces apagadas no se inyecta: el CO₂ no lleva color, igual que en Estado.
  const ux07GasDeNoche = () => ux07Chip("gas")?.textContent === "En objetivo" && !["ok", "warn", "bad"].some((x) => ux07Chip("gas").classList.contains(x)) && ux07Marca("gas")?.hidden;
  const ux07EnBanda = (id) => {
    const chip = ux07Chip(id), marca = ux07Marca(id);
    // El chip dice «En objetivo»; antes «En banda».
    return chip?.textContent === "En objetivo" && chip.classList.contains("ok") && marca?.hidden;
  };

  await test("ambiente: con la pantalla abierta, perder y recuperar la fuente se ve en el refresco", async () => {
    const sala = ux07Sala();
    await ux07ConReloj(() => conEstado(sala.mod, async (fx) => {
      assert(ux07EnBanda("hr") && ux07EnBanda("temp") && ux07EnBanda("gas"), "arranque: " + ["hr", "temp", "gas"].map((id) => id + "=" + ux07Chip(id)?.textContent).join(" "));
      const tarjeta = $('[data-control="hr"]');
      fx.controllers = sala.sinHr();
      await until(() => ux07Caido("hr"), "Sin lectura y el aviso tras perder la fuente", 2000);
      assert(ux07EnBanda("temp") && ux07EnBanda("gas"), "la caída de hr cambió otra tarjeta: " + ux07Chip("temp")?.textContent + " / " + ux07Chip("gas")?.textContent);
      assert($('[data-control="hr"]') === tarjeta, "la caída reemplazó la tarjeta");
      fx.controllers = sala.enBanda();
      await until(() => ux07EnBanda("hr") && ux07Marca("hr").hidden, "En banda al recuperar la fuente", 2000);
      assert(ux07EnBanda("temp") && ux07EnBanda("gas"), "la recuperación movió otra tarjeta");
    }, "controladores", sala.override));
  });

  await test("ambiente: el refresco cambia día/noche y fase, y un objetivo escrito queda en su celda", async () => {
    const sala = ux07Sala();
    await ux07ConReloj(() => conEstado(sala.mod, async (fx) => {
      assert(ux07Origen("hr") === "De la fase · Prueba, día", "origen de día: " + ux07Origen("hr"));
      assert(ux07Origen("temp") === "De la fase · Prueba, día", "origen de temperatura: " + ux07Origen("temp"));
      assert(/62,5\u00a0%/.test(ux07Frase("hr")) && /57,5\u00a0%/.test(ux07Frase("hr")), "frase de día: " + ux07Frase("hr"));
      assert(/25\u00a0°C/.test(ux07Frase("temp")) && /23\u00a0°C/.test(ux07Frase("temp")), "frase de temperatura: " + ux07Frase("temp"));
      assert(ux07Obj("gas").value === "1000" && ux07Origen("gas") === "Propio de este ambiente · Prueba, día", "el CO₂ de día: " + ux07Obj("gas").value + " / " + ux07Origen("gas"));
      await escribir(ux07Obj("hr"), "58");
      ux07Obj("hr").blur();
      assert(ux07Celda("hr", "Prueba", "day").value === "58" && ux07Origen("hr") === "Propio de este ambiente · Prueba, día", "el 58 no quedó en el día: " + ux07Celda("hr", "Prueba", "day")?.value + " / " + ux07Origen("hr"));
      fx.light.state = "off";
      await until(() => ux07Origen("hr") === "De la fase · Prueba, noche" && ux07Obj("hr").value === "", "la noche no reemplazó el objetivo visible: " + ux07Origen("hr") + " / " + ux07Obj("hr").value, 2000);
      assert(ux07Celda("hr", "Prueba", "day").value === "58", "la noche pisó el objetivo de día escrito");
      assert(/42,5\u00a0%/.test(ux07Frase("hr")) && /37,5\u00a0%/.test(ux07Frase("hr")), "la frase no pasó a la noche: " + ux07Frase("hr"));
      assert(/19\u00a0°C/.test(ux07Frase("temp")) && /17\u00a0°C/.test(ux07Frase("temp")) && ux07Origen("temp") === "De la fase · Prueba, noche", "la temperatura no pasó a la noche: " + ux07Origen("temp") + " / " + ux07Frase("temp"));
      assert(ux07Obj("gas").value === "1000" && ux07Origen("gas") === "Propio de este ambiente · Prueba, día", "de noche el CO₂ dejó el objetivo de día: " + ux07Obj("gas").value + " / " + ux07Origen("gas"));
      fx.phase = "flora";
      await until(() => ux07Origen("hr") === "De la fase · Floración, noche", "la fase no pasó a Floración: " + ux07Origen("hr"), 2000);
      assert(/52,5\u00a0%/.test(ux07Frase("hr")) && /47,5\u00a0%/.test(ux07Frase("hr")), "la frase no usa la noche de Floración: " + ux07Frase("hr"));
      assert(ux07Celda("hr", "Prueba", "day").value === "58", "cambiar de fase pisó el objetivo escrito");
      assert(ux07Obj("gas").value === "1100" && ux07Origen("gas") === "Propio de este ambiente · Floración, día", "el CO₂ no siguió el día de la fase nueva: " + ux07Obj("gas").value + " / " + ux07Origen("gas"));
      assert(ux07EnBanda("hr") && ux07EnBanda("temp") && ux07GasDeNoche(), "cambiar la franja alteró el estado operativo");
    }, "controladores", sala.override));
  });

  await test("ambiente: un borrador, el foco y las tarjetas abiertas sobreviven al refresco", async () => {
    const sala = ux07Sala();
    await ux07ConReloj(() => conEstado(sala.mod, async (fx) => {
      const hr = $('[data-control="hr"]');
      const editor = $("details.editor", hr), avanzado = $("details.avanzado", hr), combinar = $(".combinar-puntos", hr);
      editor.open = true; avanzado.open = true; combinar.open = true;
      const banda = campo(hr, "Banda total (puntos)"), nombre = campo(hr, "Nombre (opcional)");
      await escribir(ux07Obj("hr"), "58");
      await escribir(banda, "8");
      await escribir(nombre, "Borrador humedad");
      nombre.blur();
      await agregarParaTest("Agregar ambiente");
      const nuevo = $$("#app .card[data-control]").find((c) => $(".estado-control", c)?.textContent === "Nuevo, sin guardar");
      assert(nuevo && $("details.editor", nuevo).open, "no quedó el ambiente nuevo abierto");
      const nombreNuevo = campo(nuevo, "Nombre (opcional)"), idNuevo = campo(nuevo, "ID");
      await escribir(nombreNuevo, "nuevo-borrador");
      await escribir(idNuevo, "extra");
      nombreNuevo.focus();
      await until(() => !$(".barra-guardar").hidden, "el borrador no marcó cambios sin guardar");
      fx.controllers = sala.sinHr();
      fx.light.state = "off";
      await until(() => ux07Caido("hr") && ux07Origen("hr") === "De la fase · Prueba, noche", "el refresco no actualizó la tarjeta con borrador: " + ux07Chip("hr")?.textContent + " / " + ux07Origen("hr"), 2000);
      assert($('[data-control="hr"]') === hr, "el refresco reemplazó la tarjeta editada");
      assert(editor.open && avanzado.open && combinar.open, "el refresco cerró un plegable");
      assert(document.activeElement === nombreNuevo, "el refresco sacó el foco del nombre nuevo");
      assert(nombre.value === "Borrador humedad" && banda.value === "8" && ux07Celda("hr", "Prueba", "day").value === "58", "se perdió el borrador: " + [nombre.value, banda.value, ux07Celda("hr", "Prueba", "day")?.value].join(" / "));
      assert(ux07Obj("hr").value === "" && /44\u00a0%/.test(ux07Frase("hr")) && /36\u00a0%/.test(ux07Frase("hr")), "la frase no siguió la banda editada de noche: " + ux07Obj("hr").value + " / " + ux07Frase("hr"));
      assert(nuevo.isConnected && $("details.editor", nuevo).open && $(".estado-control", nuevo).textContent === "Nuevo, sin guardar", "se perdió el ambiente sin guardar");
      assert(nombreNuevo.value === "nuevo-borrador" && idNuevo.value === "extra", "se perdió el alta: " + nombreNuevo.value + " / " + idNuevo.value);
      assert($("#app > .alta-editor").open, "se cerró el alta");
      assert(!$(".barra-guardar").hidden, "el refresco dio por guardado el borrador");
      assert(ux07EnBanda("temp") && ux07GasDeNoche(), "el borrador de hr cambió el estado de otra tarjeta");
    }, "controladores", sala.override));
  });

  await test("ambiente: una respuesta vieja no devuelve En banda ni la franja anterior", async () => {
    const sala = ux07Sala();
    await ux07ConReloj(() => conEstado(sala.mod, async (fx) => {
      assert(ux07EnBanda("hr") && ux07Origen("hr") === "De la fase · Prueba, día", "antes de la carrera: " + ux07Chip("hr")?.textContent + " / " + ux07Origen("hr"));
      const f1 = window.fetch, viejo = JSON.parse(JSON.stringify(fx)), nuevo = JSON.parse(JSON.stringify(fx));
      nuevo.phase = "flora"; nuevo.light.state = "off"; nuevo.controllers = sala.sinHr();
      let pedidos = 0, liberarViejo = null;
      const cuerpo = (x) => new Response(JSON.stringify(x), {status: 200, headers: {"Content-Type": "application/json"}});
      window.fetch = (u, o) => {
        if (!String(u).endsWith("/cp/api/state")) return f1(u, o);
        pedidos++;
        if (pedidos === 1) return new Promise((resolve) => { liberarViejo = () => resolve(cuerpo(viejo)); });
        return Promise.resolve(cuerpo(nuevo));
      };
      try {
        await until(() => pedidos >= 2, "dos lecturas de state");
        await until(() => ux07Caido("hr") && ux07Origen("hr") === "De la fase · Floración, noche", "la lectura nueva no se aplicó: " + ux07Chip("hr")?.textContent + " / " + ux07Origen("hr"), 2000);
        assert(ux07Obj("gas").value === "1100" && /día/.test(ux07Origen("gas")) && /Floración/.test(ux07Origen("gas")), "el CO₂ no quedó en el día de Floración: " + ux07Obj("gas").value + " / " + ux07Origen("gas"));
        clearInterval(timer); timer = null;
        liberarViejo();
        await sleep(120);
        assert(ux07Caido("hr") && ux07Origen("hr") === "De la fase · Floración, noche", "la respuesta vieja volvió a «" + ux07Chip("hr")?.textContent + "» / " + ux07Origen("hr"));
        assert(ux07Obj("gas").value === "1100" && ux07Origen("gas") === "Propio de este ambiente · Floración, día", "la respuesta vieja devolvió el CO₂ de Prueba: " + ux07Obj("gas").value + " / " + ux07Origen("gas"));
        assert(ux07EnBanda("temp"), "la respuesta vieja cambió la temperatura: " + ux07Chip("temp")?.textContent);
      } finally { window.fetch = f1; }
    }, "controladores", sala.override));
  });

  await test("ambiente: el objetivo enfocado conserva la franja y el próximo carácter", async () => {
    const sala = ux07Sala();
    await ux07ConReloj(() => conEstado(sala.mod, async (fx) => {
      const hr = $('[data-control="hr"]');
      $("details.editor", hr).open = true;
      const obj = ux07Obj("hr");
      await escribir(obj, "58");
      obj.focus();
      assert(document.activeElement === obj && ux07Origen("hr") === "Propio de este ambiente · Prueba, día", "antes del refresco: " + ux07Origen("hr"));
      fx.light.state = "off";
      await until(() => ux07Origen("temp") === "De la fase · Prueba, noche", "el refresco no pasó la temperatura a la noche: " + ux07Origen("temp"), 2000);
      assert(document.activeElement === obj, "el refresco sacó el foco del objetivo");
      assert(obj.value === "58" && ux07Origen("hr") === "Propio de este ambiente · Prueba, día", "el refresco cambió el objetivo enfocado: " + obj.value + " / " + ux07Origen("hr"));
      fx.phase = "flora";
      await until(() => ux07Origen("temp") === "De la fase · Floración, noche", "el refresco no pasó la temperatura a Floración: " + ux07Origen("temp"), 2000);
      assert(ux07Origen("hr") === "Propio de este ambiente · Prueba, día", "la fase movió el rótulo del objetivo enfocado: " + ux07Origen("hr"));
      await escribir(obj, "59");
      assert(ux07Celda("hr", "Prueba", "day").value === "59", "el carácter no quedó en el día de Prueba: " + ux07Celda("hr", "Prueba", "day")?.value);
      assert(ux07Celda("hr", "Prueba", "night").value === "" && ux07Celda("hr", "Floración", "night").value === "", "el carácter cayó en otra celda: noche Prueba=" + ux07Celda("hr", "Prueba", "night")?.value + " noche Floración=" + ux07Celda("hr", "Floración", "night")?.value);
      obj.blur();
      await until(() => ux07Origen("hr") === "De la fase · Floración, noche" && obj.value === "", "al salir el foco no sincronizó con la franja vigente: " + ux07Origen("hr") + " / " + obj.value, 2000);
      assert(ux07Celda("hr", "Prueba", "day").value === "59", "sincronizar pisó el día que se estaba editando");
    }, "controladores", sala.override));
  });

  // Retiene cada /state. soltar(i) arma el cuerpo en ese momento, así ve el fx ya cambiado.
  function ux07Retener(f1) {
    const pendientes = [];
    window.fetch = (u, o) => String(u).endsWith("/cp/api/state")
      ? new Promise((resolve) => pendientes.push(() => f1(u, o).then(resolve)))
      : f1(u, o);
    const soltar = (i) => { const fn = pendientes[i]; if (!fn) return; pendientes[i] = null; fn(); };
    const soltarTodos = () => pendientes.forEach((fn) => fn && fn());
    return {pendientes, soltar, soltarTodos};
  }

  await test("ambiente: una lectura más lenta que el refresco igual se aplica", async () => {
    const sala = ux07Sala();
    await ux07ConReloj(() => conEstado(sala.mod, async (fx) => {
      assert(ux07EnBanda("hr"), "arranque: " + ux07Chip("hr")?.textContent);
      clearInterval(timerQuien); timerQuien = null;
      const f1 = window.fetch, ret = ux07Retener(f1);
      try {
        await until(() => ret.pendientes.length >= 2, "dos lecturas de state en vuelo");
        fx.controllers = sala.sinHr();
        ret.soltar(0);
        await until(() => ux07Caido("hr"), "la lectura lenta no se aplicó: " + ux07Chip("hr")?.textContent, 2000);
      } finally { window.fetch = f1; ret.soltarTodos(); }
    }, "controladores", sala.override));
  });

  await test("frescura: una lectura más lenta que el refresco vuelve a En vivo", async () => {
    const sala = ux07Sala();
    await conEstado(sala.mod, async () => {
      clearInterval(timer); timer = null;
      clearInterval(timerQuien); timerQuien = null;
      await sleep(200);
      const f1 = window.fetch, ret = ux07Retener(f1);
      try {
        const p1 = api("state");
        await until(() => ret.pendientes.filter(Boolean).length >= 1, "primer state");
        const p2 = api("state");
        await until(() => ret.pendientes.filter(Boolean).length >= 2, "segundo state en vuelo");
        ultimoOk = Date.now() - 60000; pintarFrescura();
        assert(/hace/i.test($("#frescura").title), "precondición de frescura: " + $("#frescura").title);
        ret.soltar(0);
        await p1;
        pintarFrescura();
        assert(/Master responde/.test($("#frescura").title) && $("#frescura").classList.contains("bueno"), "la lectura lenta no renovó la frescura: " + $("#frescura").title);
      } finally { window.fetch = f1; ret.soltarTodos(); }
    }, "controladores", sala.override);
  });

  await test("cabecera: una respuesta vieja no revierte Quién maneja", async () => {
    const vent = {key: "potencia/vent", on: true, observed: true, manual: false, owner: "base", cause: "ventilación", since_s: 12};
    await conEstado((fx) => { fx.outputs = [{...vent}]; }, async (fx) => {
      const fila = () => $(".quien-lista [data-salida='potencia/vent']");
      await until(() => fila()?.textContent.includes("Ventilación permanente"), "la cabecera no arrancó en ventilación: " + fila()?.textContent);
      clearInterval(timer); timer = null;
      clearInterval(timerQuien); timerQuien = null;
      await sleep(200);
      const viejo = JSON.parse(JSON.stringify(fx)), nuevo = JSON.parse(JSON.stringify(fx));
      Object.assign(nuevo.outputs[0], {on: false, observed: true, manual_cmd: {on: false}, owner: "manual", cause: "manual", manual: true});
      const cuerpo = (x) => new Response(JSON.stringify(x), {status: 200, headers: {"Content-Type": "application/json"}});
      const f1 = window.fetch, pendientes = [];
      let n = 0;
      window.fetch = (u, o) => {
        if (!String(u).endsWith("/cp/api/state")) return f1(u, o);
        const dato = n++ === 0 ? viejo : nuevo;
        return new Promise((resolve) => pendientes.push(() => resolve(cuerpo(dato))));
      };
      const soltar = (i) => { const fn = pendientes[i]; if (!fn) return; pendientes[i] = null; fn(); };
      try {
        const p1 = pintarQuien(generation);
        await until(() => pendientes.filter(Boolean).length >= 1, "primer pedido de la cabecera");
        const p2 = pintarQuien(generation);
        await until(() => pendientes.filter(Boolean).length >= 2, "segundo pedido de la cabecera");
        soltar(1);
        await p2;
        await until(() => fila().textContent.includes("Manual · Pidió apagar"), "la lectura nueva no llegó a Quién maneja: " + fila().textContent);
        soltar(0);
        await p1;
        await sleep(80);
        const texto = fila().textContent;
        assert(texto.includes("Manual · Pidió apagar") && !texto.includes("Ventilación permanente"), "la respuesta vieja revirtió Quién maneja: " + texto);
      } finally { window.fetch = f1; pendientes.forEach((fn) => fn && fn()); }
    }, "controladores", {});
  });
