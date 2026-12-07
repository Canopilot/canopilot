await test("avisos sistema: traduce señal y controlador sin cambiar texto propio", async () => {
  const html = await (await fetch("/cp/")).text(), idioma = localStorage.getItem("cp-web:idioma");
  const frames = [];
  const alerts = [
    {key: "sin-senal:aire", text: "Aire split sin señal", age_s: 60},
    {key: "sin-dato:vpd", text: "Controlador VPD bancales sin dato válido: apagó sus salidas", age_s: 60},
    {key: "regla:propia:Temperatura normal de nuevo", text: "Temperatura normal de nuevo", age_s: 60},
    {key: "manual-largo:vent", text: "Ventilador está en manual hace más de 12 h", age_s: 60},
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
      await until(() => frame.contentDocument?.querySelector(".avisos-activos")?.textContent.includes("Aire split"), "avisos " + lang);
      const texto = frame.contentDocument.querySelector(".avisos-activos").textContent;
      if (lang === "en") {
        assert(texto.includes("Aire split has no signal"), "no traduce sin señal: " + texto);
        assert(texto.includes("Controller VPD bancales has no valid reading: its outputs were turned off"), "no traduce controlador");
        assert(texto.includes("Ventilador has been in manual mode for over 12 h"), "no traduce manual largo");
        assert(texto.includes("Temperatura normal de nuevo"), "tradujo el texto de una regla del usuario");
      } else assert(alerts.every((a) => texto.includes(a.text)), "cambió el castellano");
    }
  } finally {
    frames.forEach((f) => f.remove());
    if (idioma === null) localStorage.removeItem("cp-web:idioma"); else localStorage.setItem("cp-web:idioma", idioma);
  }
});
