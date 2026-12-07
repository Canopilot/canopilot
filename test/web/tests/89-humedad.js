// aviso absoluto de humedad alta (rh_high_pct). «Desvío de humedad» sólo cuenta contra el objetivo de un
// ambiente: con 88 % HR y un objetivo alto, la humedad alta avisa igual. El umbral vive en Ajustes › Avisos, justo después.
await test("ajustes: humedad alta (85, 0 = apagado) junto al desvío de humedad; valida 0 o 50-100 y se guarda", async () => {
  const base = await get("settings");
  const f0 = window.fetch, posts = [];
  window.fetch = (u, o) => {
    if (String(u).endsWith("/cp/api/settings")) {
      if (o?.method === "POST") posts.push(JSON.parse(o.body));
      return Promise.resolve(new Response(JSON.stringify(o?.method === "POST" ? {ok: true} : {...base, rh_high_pct: 85})));
    }
    return f0(u, o);
  };
  const poner = async (input, valor) => { input.value = valor; input.dispatchEvent(new Event("input", {bubbles: true})); await sleep(30); };
  try {
    await abrir("ajustes"); abrirEditores();
    let input = $('[data-campo="rh_high_pct"]');
    assert(input, "falta el campo de humedad alta");
    assert(Number(input.value) === 85, "el default tendría que ser 85: " + input.value);
    assert(input.parentElement.previousElementSibling === $('[data-campo="relative_rh_pct"]').parentElement,
      "tendría que ir justo después de «Desvío de humedad»");
    assert(/Humedad alta/.test(input.parentElement.querySelector("label").textContent), "falta el rótulo: " + input.parentElement.textContent);
    for (const malo of ["49", "101", "0.5", ""]) {
      await poner(input, malo);
      assert(guardarPantalla().disabled, malo + " tendría que bloquear Guardar");
    }
    await poner(input, "49");
    assert(/entre 50 y 100 \(o 0 para apagar\)/.test(input.parentElement.textContent), "falta el mensaje del rango: " + input.parentElement.textContent);

    await poner(input, "90");
    assert(!guardarPantalla().disabled, "90 tendría que dejar guardar");
    await clic(guardarPantalla());
    await until(() => posts.length === 1, "guardar humedad alta en 90");
    assert(posts[0].rh_high_pct === 90, "no mandó 90: " + JSON.stringify(posts[0]));
    assert(posts[0].relative_rh_pct === (base.relative_rh_pct ?? 15),"tocó el desvío de humedad: " + JSON.stringify(posts[0]));

    await abrir("ajustes"); abrirEditores();
    input = $('[data-campo="rh_high_pct"]');
    await poner(input, "0");
    assert(!guardarPantalla().disabled, "0 (apagado) tendría que dejar guardar");
    await clic(guardarPantalla());
    await until(() => posts.length === 2, "guardar humedad alta apagada");
    assert(posts[1].rh_high_pct === 0, "no mandó 0: " + JSON.stringify(posts[1]));
  } finally { window.fetch = f0; }
});
await test("avisos: «Humedad alta» y su vuelta se traducen, sólo con la clave del master", async () => {
  assert(TRADUCCIONES_AVISOS.some(({re}) => re.test("Humedad normal de nuevo")), "falta la traducción de la vuelta");
  const html = await (await fetch("/cp/")).text(), idioma = localStorage.getItem("cp-web:idioma");
  const frames = [];
  const alerts = [
    {key: "rh-alta", text: "Humedad alta: 88 % (límite 85 %)", age_s: 60},
    {key: "regla:propia:Humedad alta", text: "Humedad alta: 90 % (límite 80 %)", age_s: 60},
  ];
  const stub = () => {
    history.replaceState = () => {};
    localStorage.setItem("cp-web:idioma", JSON.stringify(window.__lang));
    const real = window.fetch.bind(window);
    window.fetch = (url, opts) => String(url).endsWith("/cp/api/alerts") ? Promise.resolve(new Response(JSON.stringify({active: window.__alerts, history: []}))) : real(url, opts);
  };
  try {
    for (const lang of ["en", "es"]) {
      const frame = document.createElement("iframe"); frame.hidden = true;
      frame.srcdoc = html.replace("<body>", "<body><script>window.__lang=" + JSON.stringify(lang) + ";window.__alerts=" + JSON.stringify(alerts) + ";(" + stub.toString() + ")();<" + "/script>");
      frames.push(frame); document.body.append(frame);
      await until(() => frame.contentDocument?.querySelector(".avisos-activos")?.textContent.match(/Humedad alta|High humidity/), "avisos " + lang);
      const texto = frame.contentDocument.querySelector(".avisos-activos").textContent;
      if (lang === "en") {
        assert(texto.includes("High humidity: 88 % (limit 85 %)"), "no traduce la humedad alta: " + texto);
        assert(texto.includes("Humedad alta: 90 % (límite 80 %)"), "tradujo el texto de una regla del usuario: " + texto);
      } else assert(alerts.every((a) => texto.includes(a.text)), "cambió el castellano: " + texto);
    }
  } finally {
    frames.forEach((f) => f.remove());
    if (idioma === null) localStorage.removeItem("cp-web:idioma"); else localStorage.setItem("cp-web:idioma", idioma);
  }
});
