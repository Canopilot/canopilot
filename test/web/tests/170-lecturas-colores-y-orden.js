// Estado, Fases y Equipos: colores de las lecturas, contraste, fechas, orden de Fases y encabezado de Equipos.
// Aserciones incondicionales: si falta el elemento, falla.
const tokenColor = (nombre) => {
  const probe = document.createElement("span");
  probe.style.color = "var(" + nombre + ")";
  document.body.append(probe);
  try { return getComputedStyle(probe).color; } finally { probe.remove(); }
};
const tokenDefinido = (nombre) => getComputedStyle(document.body).getPropertyValue(nombre).trim() !== "";
const conTemas = (fn) => {
  const tema = document.documentElement.dataset.theme;
  try { for (const t of ["light", "dark"]) { document.documentElement.dataset.theme = t; fn(t); } }
  finally { if (tema === undefined) delete document.documentElement.dataset.theme; else document.documentElement.dataset.theme = tema; }
};
const neutro = (color) => { const n = color.match(/[\d.]+/g).slice(0, 3).map(Number); return Math.abs(n[0] - n[1]) <= 2 && Math.abs(n[1] - n[2]) <= 2; };
const fixtureEstadoCuatro = {
  phases: {phases: [{name: "prueba", lights_on: "06:00", light_minutes: 720, day: {temp: 24, rh: 60, vpd: 1.1, co2: 1000}, night: {temp: 18, rh: 50, vpd: 0.9, co2: 1000}}]},
  controllers: {controllers: [
    {id: "temp", variable: "temp", band: 4, enabled: true, targets: [{phase: "prueba", day: 24, night: 18}]},
    {id: "rh", variable: "rh", band: 5, enabled: true, targets: [{phase: "prueba", day: 60, night: 50}]},
    {id: "vpd", variable: "vpd", band: 0.15, enabled: true, targets: [{phase: "prueba", day: 1.1, night: 0.9}]},
    {id: "gas", variable: "co2", band: 100, enabled: true, targets: [{phase: "prueba", day: 1000, night: 1000}]}]
    .map((c) => ({...c, today: {day_in: 134, day_total: 200, night_in: 20, night_total: 80}}))},
};

await test("cada número de las tarjetas de Estado lleva su color de estado (temp, rh, vpd, co2)", async () => {
  await conEstado((fx) => {
    fx.phase = "prueba"; fx.light.state = "on";
    fx.sensors = [{key: "clima/temp", value: 24, age_s: 2}, {key: "clima/rh", value: 60, age_s: 2}, {key: "clima/vpd", value: 1.1, age_s: 2}, {key: "clima/co2", value: 800, age_s: 2}];
    fx.controllers = [{id: "temp", variable: "temp", value: 24, target: 24, why: "in_band", active: true}, {id: "rh", variable: "rh", value: 60, target: 60, why: "in_band", active: true},
      {id: "vpd", variable: "vpd", value: 1.1, target: 1.1, why: "in_band", active: true}, co2Vivo({value: 800})];
  }, async () => {
    for (const v of ["temp", "rh", "vpd", "co2"]) {
      const m = $(".metric." + v);
      assert(m, "falta la tarjeta " + v);
      const cifra = $(".big .valor", m);
      assert(cifra, "falta el número de " + v);
      const clase = m.dataset.estado;
      assert(["ok", "warn", "bad", "neutral"].includes(clase), v + " sin clase de color: «" + clase + "»");
      conTemas((t) => {
        const color = getComputedStyle(cifra).color;
        if (clase === "neutral") {
          for (const otro of ["--ok", "--warn", "--danger"]) assert(color !== tokenColor(otro), "el número de " + v + " (neutro) pinta de estado en " + t + ": " + color);
          return;
        }
        const token = clase === "bad" ? "--danger" : "--" + clase;
        assert(tokenDefinido(token), "el token " + token + " no está definido");
        assert(color === tokenColor(token), "el número de " + v + " (" + clase + ") no usa " + token + " en " + t + ": " + color);
      });
    }
  }, "estado", fixtureEstadoCuatro);
});

await test("las barras «En objetivo hoy» de Estado tienen contraste por tema", async () => {
  const luminancia = (color) => color.match(/[\d.]+/g).slice(0, 3).map(Number).reduce((suma, canal, i) => {
    const rgb = canal / 255;
    return suma + [0.2126, 0.7152, 0.0722][i] * (rgb <= 0.04045 ? rgb / 12.92 : ((rgb + 0.055) / 1.055) ** 2.4);
  }, 0);
  const reglas = [];
  // Estado pinta «En objetivo hoy» por .objetivo-hoy, sin reglas por data-franja: día y noche van en el rótulo.
  const recorrer = (lista) => { for (const r of [...lista]) { if (r.cssRules) recorrer(r.cssRules); if (r.selectorText && /objetivo-hoy/.test(r.selectorText) && /barra-banda/.test(r.selectorText)) reglas.push(r); } };
  for (const hoja of document.styleSheets) recorrer(hoja.cssRules);
  assert(reglas.length >= 2, "no hay reglas de color de la barra «En objetivo hoy»: " + reglas.length);
  for (const r of reglas) assert(!/var\(--(info|accent)\)/.test(r.cssText), "azul o acento en " + r.selectorText + ": " + r.cssText);
  // Ambiente dice el mismo porcentaje en una línea de texto, sin barra (control.js, enObjetivoHoy).
  for (const pantalla of ["estado"]) {
    await conEstado((fx) => { fx.phase = "prueba"; fx.light.state = "on"; }, async () => {
      const barras = {};
      for (const franja of ["day", "night"]) {
        barras[franja] = await until(() => {
          const elementos = $$('.en-banda-fila[data-franja="' + franja + '"] .barra-banda i');
          return elementos.length && elementos;
        }, "la barra de " + franja + " en " + pantalla);
      }
      conTemas((tema) => {
        for (const [franja, elementos] of Object.entries(barras)) {
          for (const barra of elementos) {
            const fondo = getComputedStyle(barra).backgroundColor;
            // El verde de «en objetivo» y el acento son el mismo color: lo que no puede ser es azul.
            assert(fondo === tokenColor("--ok") || fondo === tokenColor("--poco"), pantalla + " " + franja + " no usa el verde ni el ámbar de los estados en " + tema + ": " + fondo);
            // Día y noche no se distinguen por color sino por el rótulo de la barra.
            assert(barra.parentElement.getAttribute("aria-label").includes(franja === "day" ? "de día" : "de noche"), pantalla + " no dice si la barra es de día o de noche: " + barra.parentElement.getAttribute("aria-label"));
            assert(/\d+\s*%/.test($("b", barra.closest(".en-banda-fila"))?.textContent || ""), pantalla + " perdió el porcentaje de " + franja);
            {
              const relleno = luminancia(fondo), pista = luminancia(getComputedStyle(barra.parentElement).backgroundColor);
              const contraste = (Math.max(relleno, pista) + 0.05) / (Math.min(relleno, pista) + 0.05);
              assert(contraste >= 3, tema + " " + franja + " queda por debajo de 3:1 (" + contraste.toFixed(2) + ")");
            }
          }
        }
      });
    }, pantalla, fixtureEstadoCuatro);
  }
});

await test("la temperatura es verde hasta ±1 °C, en colorLectura y en Estado (banda 4, objetivo 24, 25,5 amarillo)", async () => {
  for (const [valor, clase] of [[25, "ok"], [23, "ok"], [24, "ok"], [25.5, "warn"], [22.5, "warn"]]) {
    const r = colorLectura("temp", valor, 24, {band: 4});
    assert(r.clase === clase, "colorLectura temp " + valor + " con objetivo 24 → " + r.clase + " (esperado " + clase + ")");
  }
  await conEstado((fx) => {
    fx.phase = "prueba"; fx.light.state = "on"; fx.sensors = [{key: "clima/temp", value: 25.5, age_s: 2}];
    fx.controllers = [{id: "temp", variable: "temp", value: 25.5, target: 24, why: "in_band", active: true}];
  }, async () => {
    const m = $(".metric.temp");
    assert(m && m.dataset.estado === "warn", "Estado: 25,5 con objetivo 24 y banda 4 da «" + (m && m.dataset.estado) + "», esperado warn");
  }, "estado", {phases: fixtureEstadoCuatro.phases, controllers: {controllers: [{id: "temp", variable: "temp", band: 4, enabled: true, targets: [{phase: "prueba", day: 24, night: 18}]}]}});
});

await test("un DD/MM que cae en otro año muestra el año al salir del campo", () => conDiseno(async ({data}) => {
  data.phases.automatic = true;
  await abrir("fases");
  const hoy = (await get("state")).time.local.slice(0, 10);
  const manana = new Date(Date.parse(hoy + "T00:00:00Z") + 864e5).toISOString().slice(0, 10);
  const anioResuelto = String(Number(hoy.slice(0, 4)) + 1);
  const ddmm = hoy.slice(8, 10) + "/" + hoy.slice(5, 7);
  const esperado = anioResuelto !== manana.slice(0, 4) ? ddmm + "/" + anioResuelto : ddmm;
  const puntual = $("[data-cambio-puntual]"); puntual.open = true;
  const on = campo(puntual, "Fecha de transición");
  await escribir(on, ddmm.replace("/", ""));
  on.dispatchEvent(new Event("blur"));
  await sleep(50);
  assert(on.value === esperado, "al salir del campo dice «" + on.value + "», esperado «" + esperado + "» (mínimo " + manana + ")");
}));

await test("el orden de Fases es automático, historial, Compartir ciclo y el plan con su CO₂", () => conDiseno(async ({data}) => {
  data.phases.automatic = true;
  // El selector de ambiente de CO₂ sólo aparece con dos o más ambientes de CO₂ (para elegir cuál).
  data.controllers.controllers = data.controllers.controllers.filter((c) => c.variable !== "co2")
    .concat([controlCo2, {...controlCo2, id: "gas2", name: "Gas 2"}]);
  await abrir("fases");
  const app = $("#app");
  const texto = (el) => el.textContent.trim();
  const orden = [
    // El interruptor de Fases se rotula «Cambio automático por fecha»; antes «Cambiar de fase automáticamente».
    ["Cambio automático por fecha", $$("label", app).find((e) => /Cambio automático por fecha/.test(texto(e)))],
    ["historial del ciclo", $("details[data-ciclo-historial] > summary", app)],
    ["Compartir ciclo", $("details[data-plantilla-ciclo] > summary", app)],
    ["Agregar fase", $("[data-abrir-alta-fase]", app)],
    ["Ambiente de CO₂", $("[data-ambiente-co2]", app)],
  ];
  for (const [nombre, el] of orden) assert(el, "falta «" + nombre + "» en Fases");
  for (let i = 1; i < orden.length; i++) {
    const [antes, a] = orden[i - 1], [despues, b] = orden[i];
    assert(a.compareDocumentPosition(b) & Node.DOCUMENT_POSITION_FOLLOWING, "«" + despues + "» no va después de «" + antes + "»");
  }
}));

await test("la tarjeta VPD con chip de equipo no repite «Ambiente «…»»", async () => {
  await conEstado((fx) => {
    fx.phase = "prueba"; fx.light.state = "on";
    fx.sensors = [{key: "clima/temp", value: 24, age_s: 2}, {key: "clima/rh", value: 60, age_s: 2}, {key: "clima/vpd", value: 1.4, age_s: 2}];
    fx.controllers = [{id: "vpd", variable: "vpd", value: 1.4, target: 1.1, why: "demand", active: true}];
    fx.outputs = [{key: "prueba/deshumidificador", on: true, observed: true, manual: false, owner: "controlador", cause: "controlador:vpd (demand)"}];
  }, async () => {
    const m = $(".metric.vpd");
    assert(m, "falta la tarjeta VPD");
    // La tarjeta VPD ya no lleva chip de equipo: el Deshumidificador prendido se ve en su salida de Estado.
    const salida = $$("#app details.salida").find((x) => x.dataset.key === "prueba/deshumidificador");
    assert(salida && /Deshumidificador/.test(salida.textContent) && /prendid/i.test(salida.textContent), "Estado no muestra el Deshumidificador prendido: " + (salida && salida.textContent));
    assert(!/Ambiente «/.test(m.innerText), "la tarjeta VPD repite el ambiente junto al chip: " + m.innerText);
    assert(!/Lectura de /.test(m.innerText), "la portada repite «Lectura de …»: " + m.innerText);
  }, "estado", fixtureEstadoCuatro);
});

await test("un sensor de CO₂ sin señal deja una sola franja en Estado y «Sin lectura» en su tarjeta", async () => {
  const equipos = (await get("devices")).devices || [];
  const co2Dev = equipos.find((d) => (d.links || []).some((l) => l && (l.role === "co2" || /\/co2$/.test(l.key || ""))));
  assert(co2Dev, "ningún equipo de la sala de prueba tiene sensor de CO₂");
  await conEstado((fx) => {
    fx.phase = "prueba"; fx.light.state = "on";
    fx.devices.silent = [co2Dev.id];
    fx.controllers = [co2Vivo({value: null, no_data: true, why: "no_data"})];
  }, async () => {
    await until(() => $(".metric.co2"), "la tarjeta de CO₂");
    const franjas = $$(".salud .notice").filter((p) => /CO₂|sin respuesta|Sin señal|Sin lectura/i.test(p.textContent));
    assert(franjas.length === 1, "franjas de CO₂ sin señal en Estado: " + franjas.length + " → " + franjas.map((p) => p.textContent).join(" | "));
    const tarjeta = $(".metric.co2");
    assert(/Sin lectura/.test(tarjeta.innerText), "la tarjeta de CO₂ no dice «Sin lectura»: " + tarjeta.innerText);
    const pastilla = $("#frescura");
    assert(pastilla && /sin respuesta/.test(pastilla.textContent), "falta la pastilla de cabecera «sin respuesta»: " + (pastilla && pastilla.textContent));
  }, "estado", {phases: fixtureEstadoCuatro.phases, controllers: {controllers: [{id: "gas", variable: "co2", band: 100, enabled: true, targets: [{phase: "prueba", day: 1000, night: 1000}]}]}});
});

await test("«Actualizar lista» está en el encabezado de Equipos y visible sin quitar ningún equipo", async () => {
  await abrir("dispositivos");
  // Es un botón de ícono con su nombre en aria-label y title, no un texto visible.
  const boton = await until(() => $("#acciones button[data-actualizar-lista][aria-label='Actualizar lista']"), "el botón Actualizar lista en Equipos");
  assert(visible(boton), "«Actualizar lista» no está visible en el encabezado de Equipos");
});
