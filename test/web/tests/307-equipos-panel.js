// En una pantalla ancha, Equipos es una lista y al lado el equipo elegido; los que manejan algo van separados de los que
// sólo miden. Fases marca hoy en su barra, las curvas de Estado llevan el color de Gráficos y ningún botón se estira.
{
  const enAncho = async (ancho, hash, listo, fn) => {
    const marco = document.createElement("iframe");
    marco.style.cssText = `position:fixed;left:0;top:0;width:${ancho}px;height:900px;border:0;z-index:99;background:#fff`;
    try {
      marco.src = location.pathname + "#" + hash; document.body.append(marco);
      await until(() => marco.contentDocument && listo(marco.contentDocument), hash + " a " + ancho + " px", 12000);
      await sleep(300);
      await fn(marco.contentDocument, marco.contentWindow);
    } finally { marco.remove(); }
  };
  const fichas = (d) => [...d.querySelectorAll(".con-panel details:is(.equipo,.virtual)")];
  const abiertas = (d) => fichas(d).filter((x) => x.open);
  const cuerpo = (x) => x.querySelector(":scope > .panel-cuerpo");
  const caja = (x) => x.getBoundingClientRect();

  await test("Equipos a lo ancho: lista a la izquierda, un solo equipo abierto a la derecha, y siempre uno", () =>
    enAncho(1400, "dispositivos", (d) => fichas(d).length > 1 && abiertas(d).length, async (d) => {
      assert(abiertas(d).length === 1, "abre " + abiertas(d).length + " equipos a la vez");
      const primera = abiertas(d)[0], otra = fichas(d).find((x) => x !== primera && cuerpo(x));
      otra.querySelector("summary").click(); await sleep(150);
      assert(otra.open && !primera.open && abiertas(d).length === 1, "elegir otro no reemplaza al anterior");
      otra.querySelector("summary").click(); await sleep(150);
      assert(otra.open, "tocar el elegido lo cierra y deja la mitad derecha vacía");
      const fila = caja(otra.querySelector("summary")), panel = caja(cuerpo(otra)), todo = caja(d.querySelector(".con-panel"));
      assert(panel.left >= fila.right && panel.width > fila.width, "el equipo no se abre a la derecha de la lista: " + JSON.stringify([fila, panel]));
      assert(todo.bottom >= panel.bottom - 1, "el equipo se sale de la caja por abajo: " + todo.bottom + " < " + panel.bottom);
    }));

  await test("Equipos en el celular: un equipo se abre debajo de su fila y se vuelve a plegar", () =>
    enAncho(390, "dispositivos", (d) => fichas(d).length > 1, async (d) => {
      const fila = fichas(d).find((x) => !x.open && x.matches(".equipo"));
      assert(fila, "ningún equipo arranca plegado");
      const resumen = fila.querySelector("summary");
      resumen.click(); await sleep(100);
      assert(fila.open && caja(cuerpo(fila)).top >= caja(resumen).bottom - 1, "no se abre debajo de su fila");
      resumen.click(); await sleep(100);
      assert(!fila.open, "no se vuelve a plegar");
    }));

  await test("Equipos: los que tienen salidas van juntos y antes que los que sólo miden", () => conDiseno(async ({data}) => {
    data.devices.devices[1].status = "ok";
    await abrir("dispositivos", true);
    const orden = $$("#app .lista > :is([data-grupo-equipos], details.equipo)").map((x) => x.dataset.grupoEquipos || x.dataset.deviceId).join();
    assert(orden === "salidas,clima1,sensores,clima2", "grupos: " + orden);
    const titulos = $$("[data-grupo-equipos]").map((x) => x.textContent).join();
    assert(titulos === "Con salidas,Sólo sensores", "títulos: " + titulos);
  }));

  await test("a lo ancho ningún botón de texto se estira para llenar la fila", async () => {
    for (const hash of ["dispositivos", "estado", "aire", "ajustes", "fases", "riego"])
      await enAncho(1400, hash, (d) => d.querySelector("#app .card"), async (d, w) => {
        d.querySelectorAll("#app details:not(.equipo,.virtual)").forEach((x) => { x.open = true; });
        await sleep(200);
        const anchos = [...d.querySelectorAll("#app :is(button, a.btn)")]
          // «+ Agregar…» es una fila de la lista, sin caja.
          .filter((b) => !b.matches(".agregar") && !b.closest("[role=group],.selector-salida,.rangos") && w.getComputedStyle(b).borderTopWidth !== "0px")
          .map((b) => [Math.round(caja(b).width), b.textContent.trim()]).filter(([ancho]) => ancho > 320);
        assert(!anchos.length, hash + ": " + JSON.stringify(anchos));
      });
  });

  await test("Fases: el palito de hoy termina donde termina lo recorrido, y sin día o sin duración no se dibuja", () => conPlanFases(async ({data}) => {
    assert($("[data-plan-barra]") && !$(".plan-hoy"), "marca hoy sin saber qué día de la fase es");
    data.state.cycle = {started_on: "2026-11-01", day: 2, week: 1, entries: [{phase: "vege", started_on: "2026-11-01", days: 2}]};
    await abrir("fases");
    const hoy = $$(".plan-hoy");
    assert(hoy.length === 1 && hoy[0].parentElement.matches(".activa"), "marcas de hoy: " + hoy.length);
    const pista = hoy[0].parentElement.querySelector("i:not(.plan-hoy)"), lleno = caja(pista.firstElementChild), raya = caja(hoy[0]);
    assert(lleno.width > 0 && Math.abs(raya.left + raya.width / 2 - lleno.right) <= 2, "la marca no está donde termina lo recorrido: " + JSON.stringify([lleno, raya]));
    assert(raya.width <= 4 && raya.height > caja(pista).height, "la marca no es un palito: " + raya.width + "×" + raya.height);
    data.phases.phases[0].duration_days = null;
    await abrir("fases");
    assert($("[data-plan-barra]") && !$(".plan-hoy"), "marca hoy en una fase sin duración");
  }));

  await test("Estado: cada curva lleva el color de su medición en Gráficos", async () => {
    await abrir("estado");
    const muestra = h("i"), raiz = getComputedStyle(document.documentElement);
    const caso = h("div", {}, muestra);
    document.body.append(caso);
    try {
      for (const m of ["temp", "rh", "vpd", "co2"]) {
        const linea = document.createElementNS("http://www.w3.org/2000/svg", "path"), curva = document.createElementNS("http://www.w3.org/2000/svg", "svg");
        curva.setAttribute("class", "curva"); curva.append(linea);
        caso.append(h("div", {class: "metric " + m}, curva));
        muestra.style.color = raiz.getPropertyValue("--m-" + m);
        assert(getComputedStyle(linea).stroke === getComputedStyle(muestra).color, m + ": " + getComputedStyle(linea).stroke + " en vez de " + getComputedStyle(muestra).color);
      }
    } finally { caso.remove(); }
  });
}
