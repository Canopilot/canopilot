  await test("estado columnas: acomoda alturas distintas y conserva la prioridad y el orden móvil", async () => {
    const guardadas = await get("views"), room = (await get("state")).room, key = clavePreferencias(room);
    const local = localStorage.getItem(key), marco = document.createElement("iframe");
    const portada = portadaPorDefecto();
    marco.style.cssText = "position:fixed;left:0;top:0;width:1280px;height:1000px;border:0;z-index:99;background:#fff";
    try {
      await post("views", {pantalla: {portada, salidas: null}});
      marco.src = location.pathname + "#estado"; document.body.append(marco);
      await until(() => marco.contentDocument?.querySelector('[data-portada="salidas"]'), "Estado en escritorio", 12000);
      const w = marco.contentWindow, d = marco.contentDocument, f0 = w.fetch.bind(w);
      const estado = await get("state");
      estado.outputs = estado.outputs.filter((o) => o.key !== "aire/aire").concat([{...estado.outputs[0], key: "aire/aire", on: true, observed: true,
        manual: false, manual_cmd: null, reported: null, command: null, effective_command: null}]);
      estado.aire = {...estado.aire, enabled: true, mode: "phase", idle: "", output: "aire/aire", device: "aire", setpoint: 26, target: 27, temp: 28,
        emergency: false, alarm: false, door_open: false, equipment: {device: "aire", assistant: true, configured: true}};
      estado.shortcut = {active: false};
      const shortcuts = [...atajosDePrueba().map((a) => ({...a, actions: []})), {id: "columna-atajo", name: "Ventilar toda la sala antes de entrar", minutes: 15, actions: [], icon: "aire"}];
      const tasks = ["Regar", "Regar durante el día"].map((name, i) => ({id: "columna-tarea-" + i, name, path: "irrigate", body: {zone: 1, seconds: 30}}));
      let alerta = false;
      w.fetch = (u, o) => {
        const url = String(u), respuesta = (data) => Promise.resolve(new w.Response(JSON.stringify(data)));
        if (url.endsWith("/cp/api/state")) return respuesta(estado);
        if (url.endsWith("/cp/api/shortcuts")) return respuesta({shortcuts});
        if (url.endsWith("/cp/api/tasks")) return respuesta({tasks});
        if (alerta && url.endsWith("/cp/api/alerts")) return respuesta({active: [{key: "columnas", text: "Aviso de prueba", age_s: 1}], history: [], capacity: 128});
        return f0(u, o);
      };
      w.eval("go()");
      await until(() => d.querySelector('[data-portada="salidas"]') && d.querySelector('[data-portada="atajos"]'), "Equipos y Atajos");
      const tarjeta = (id) => d.querySelector(`[data-portada="${id}"]`);
      const caja = (id) => tarjeta(id).getBoundingClientRect();
      const cerca = (a, b) => Math.abs(a - b) <= 1;
      const comprobarAtajos = (movil) => {
        const grilla = tarjeta("atajos").querySelector(".atajos");
        const estilo = w.getComputedStyle(grilla), ancho = grilla.getBoundingClientRect().width, gap = parseFloat(estilo.columnGap);
        const columnas = estilo.gridTemplateColumns.split(" ").map(parseFloat);
        const esperadas = movil ? 4 : Math.floor((ancho + gap) / (76 + gap));
        assert(columnas.length === esperadas && (movil || columnas.length > 4), "cantidad de columnas incorrecta: " + columnas);
        assert(columnas.every((n) => cerca(n, columnas[0])) && cerca(columnas.reduce((total, n) => total + n, 0) + (esperadas - 1) * gap, ancho), "las columnas no son iguales o dejan ancho libre");
        const baldosas = [...grilla.querySelectorAll(".atajo-icono")], primera = baldosas[0];
        assert(baldosas.length === 4, "faltan atajos o Agregar, o volvieron las tareas: " + baldosas.length);
        for (const [i, acceso] of baldosas.entries()) {
          const glifo = acceso.querySelector(".atajo-glifo").getBoundingClientRect();
          const titulo = acceso.querySelector(".atajo-nombre").getBoundingClientRect();
          const celda = acceso.getBoundingClientRect();
          const primeraDeFila = baldosas[i - i % esperadas].querySelector(".atajo-glifo").getBoundingClientRect();
          assert(cerca(glifo.width, 60) && cerca(glifo.height, 60) && cerca(glifo.left + glifo.width / 2, celda.left + celda.width / 2)
            && cerca(glifo.top, primeraDeFila.top) && titulo.top > glifo.bottom, "tamaño, centrado o alineación incorrectos en " + acceso.textContent);
        }
        const agregar = grilla.querySelector("[data-atajos-agregar]"), estiloAgregar = w.getComputedStyle(agregar);
        assert(estiloAgregar.textDecorationLine === "none" && estiloAgregar.fontSize === w.getComputedStyle(primera).fontSize
          && estiloAgregar.color !== w.getComputedStyle(primera).color, "Agregar conserva el estilo de enlace o perdió el color atenuado");
      };
      comprobarAtajos(false);
      const comprobarOrden = () => {
        const app = d.querySelector("#app");
        const tarjetas = [...app.children].filter((e) => e.dataset.portada && e.getBoundingClientRect().height > 0);
        const enOrden = tarjetas.map((e) => ({id: e.dataset.portada, r: e.getBoundingClientRect(), fila: Number(e.style.gridRowStart), franja: e.style.gridColumn}));
        assert(enOrden.every((t) => t.fila >= 1), "alguna tarjeta quedó sin fila de grilla");
        // Con columnas fijas las alturas difieren: el orden de lectura vale dentro de cada franja (1, 2, o 1 / -1 de las completas), no en global.
        for (const franja of new Set(enOrden.map((t) => t.franja))) {
          const grupo = enOrden.filter((t) => t.franja === franja);
          assert(grupo.every((t, i) => !i || t.fila >= grupo[i - 1].fila), `la franja «${franja}» perdió la prioridad de lectura`);
        }
        for (const [i, a] of enOrden.entries()) for (const b of enOrden.slice(i + 1)) {
          assert(a.r.right <= b.r.left || b.r.right <= a.r.left || a.r.bottom <= b.r.top || b.r.bottom <= a.r.top,
            a.id + " se superpone con " + b.id);
        }
        const estiloApp = w.getComputedStyle(app);
        const ancho = app.clientWidth - parseFloat(estiloApp.paddingLeft) - parseFloat(estiloApp.paddingRight);
        const completas = [...app.children].filter((e) => !e.dataset.portada || ["mediciones", "sensores", "notas"].includes(e.dataset.portada));
        for (const e of completas.filter((e) => e.getBoundingClientRect().height > 1))
          assert(cerca(e.getBoundingClientRect().width, ancho), (e.dataset.portada || e.className) + " no ocupa todo el ancho");
        const pilas = new Map();
        for (const e of [...app.children].filter((e) => !completas.includes(e) && e.getBoundingClientRect().height > 0)) {
          assert(e.getBoundingClientRect().width < ancho * .8 && e.getClientRects().length === 1, "tarjeta partida o sin columna: " + e.dataset.portada);
          const x = Math.round(e.getBoundingClientRect().left);
          pilas.set(x, [...(pilas.get(x) || []), e]);
        }
        for (const pila of pilas.values()) {
          pila.sort((a, b) => a.getBoundingClientRect().top - b.getBoundingClientRect().top);
          for (let i = 1; i < pila.length; i++) {
            const anterior = pila[i - 1], actual = pila[i];
            const margen = parseFloat(w.getComputedStyle(anterior).marginBottom) + parseFloat(w.getComputedStyle(actual).marginTop);
            // Una tarjeta a todo el ancho en el medio corta las dos columnas: debajo de la más larga queda su hueco.
            const cortada = completas.some((c) => c.getBoundingClientRect().height > 1 &&
              c.getBoundingClientRect().top >= anterior.getBoundingClientRect().bottom - 1 && c.getBoundingClientRect().bottom <= actual.getBoundingClientRect().top + 1);
            if (cortada) continue;
            const hueco = actual.getBoundingClientRect().top - anterior.getBoundingClientRect().bottom - margen;
            assert(hueco >= -1 && hueco <= 2, "hueco o superposición antes de " + actual.dataset.portada + ": " + hueco);
          }
        }
        const columnas = w.getComputedStyle(app).gridTemplateColumns.split(" ").map(parseFloat);
        assert(columnas.length === 2 && cerca(columnas[0], columnas[1]), "las columnas no tienen el mismo ancho: " + columnas);
        assert(d.documentElement.scrollWidth <= w.innerWidth, "la portada desborda a " + w.innerWidth + " px");
      };
      // Columnas fijas. Aire no está en la portada (su fila vive en Equipos) y a la derecha van objetivo, atajos, avisos y riego: Equipos queda a la izquierda y Atajos a su derecha aunque Equipos sea larga.
      tarjeta("salidas").style.minHeight = "740px";
      await sleep(100); comprobarOrden();
      const larga = caja("salidas"), atajos = caja("atajos");
      assert(atajos.left >= larga.right - 1, "Atajos no quedó a la derecha de Equipos: salidas " + larga.left + ".." + larga.right + ", atajos " + atajos.left);
      alerta = true; w.eval("go()");
      await until(() => d.querySelector(".avisos-activos"), "Avisos activos en escritorio");
      comprobarOrden();
      const primeros = ["atajos", "avisos", "salidas", "riego"];
      const personalizada = {visibles: portada.visibles, orden: [...primeros, ...portada.orden.filter((id) => !primeros.includes(id))]};
      const pref = w.eval("leerPreferencias(" + JSON.stringify(room) + ")"); pref.portada = personalizada;
      w.localStorage.setItem(key, JSON.stringify(pref)); w.eval("go()");
      await until(() => d.querySelector("#app [data-portada]")?.dataset.portada === "atajos", "el orden personalizado");
      w.eval("clearInterval(timer)");
      comprobarOrden();
      tarjeta("salidas").style.minHeight = "900px";
      await sleep(100); comprobarOrden();
      tarjeta("salidas").style.minHeight = "";
      const plegado = tarjeta("salidas").querySelector("details.salidas-normales");
      if (plegado) plegado.open = true;
      await sleep(100); comprobarOrden();
      for (const ancho of [1600, 960]) {
        marco.style.width = ancho + "px"; await sleep(100); comprobarOrden();
      }
      marco.style.width = "959px"; await sleep(100);
      assert(caja(primeros[1]).top >= caja(primeros[0]).bottom, "la grilla sigue activa por debajo de 960 px");
      marco.style.width = "390px"; await sleep(100);
      comprobarAtajos(true);
      const ids = [...d.querySelectorAll("#app [data-portada]")].map((e) => e.dataset.portada);
      assert(primeros.every((id, i) => ids[i] === id), "el celular perdió el orden: " + ids.join());
      for (let i = 1; i < primeros.length; i++) {
        const antes = caja(primeros[i - 1]), actual = caja(primeros[i]);
        assert(cerca(antes.left, actual.left) && cerca(antes.width, actual.width) && actual.top >= antes.bottom,
          "el celular no apila " + primeros[i]);
      }
      assert(d.documentElement.scrollWidth <= 390, "la grilla desborda en celular");
      marco.style.width = "1280px"; await sleep(100); comprobarOrden(); comprobarAtajos(false);

      marco.style.width = "390px";
      const comprobarSelector = async (ruta, selector) => {
        w.location.hash = ruta;
        const opciones = await until(() => d.querySelector(selector), "selector de íconos en " + ruta);
        const opcionesVisibles = [...opciones.children];
        const anchoFila = opciones.getBoundingClientRect();
        assert(opcionesVisibles.length === 11 && opcionesVisibles[0].querySelector("input").value === "", "faltan opciones o Sin ícono no está primero");
        assert(opciones.scrollWidth <= opciones.clientWidth + 1 && new Set(opcionesVisibles.map((o) => o.offsetTop)).size > 1
          && opcionesVisibles.every((o) => o.getBoundingClientRect().right <= anchoFila.right && o.offsetHeight >= 44),
          "el selector corta opciones o no las reparte en filas táctiles");
      };
      await comprobarSelector("#control/atajos/columna-atajo", '[data-shortcut-editor="columna-atajo"][open] .selector-icono-opciones');
      await comprobarSelector("#control/tareas/columna-tarea-0", ".tareas-editor:not([hidden]) .selector-icono-opciones");
    } finally {
      marco.remove(); await post("views", {pantalla: guardadas.pantalla || {}});
      if (local === null) localStorage.removeItem(key); else localStorage.setItem(key, local);
    }
  });
