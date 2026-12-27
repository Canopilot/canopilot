  await test("avisos del master: en inglés se traducen los conocidos y el resto queda como llega", async () => {
    const html = await (await fetch("/cp/")).text();
    const idiomaPrevio = localStorage.getItem("cp-web:idioma");
    const frames = [];
    const avisos = [
      {key: "sin-lectura:clima", text: "Clima sala sin lectura hace 12 min", age_s: 720, active: true},
      {key: "luz-noche", text: "Luz detectada en la noche hace 86 min: clima-co2 marca 30000 lx", age_s: 60, active: true},
      {key: "temp-alta", text: "Temperatura alta: 31,5 °C en Canopy (avisa desde 30 °C)", age_s: 30, active: true},
      {key: "lamparas-no-prenden", text: "Lámparas no prendió después de reiniciarse su nodo: aceptó la orden hace 10 min y sigue apagada", age_s: 20, active: true},
      {key: "luz-apagada", text: "Lámparas lleva más de 10 min sin prender en horario de luz", age_s: 20, active: true},
      {key: "luz-mantenimiento", text: "Lámparas se apagó en el equipo: la luz queda en mantenimiento hasta «Reanudar alimentación»", age_s: 20, active: true},
      {key: "temp-baja", text: "Temperatura baja: 20,3 °C en Canopy (avisa por debajo de 20 °C, se cierra tras 15 min sobre 20,5 °C)", age_s: 30, active: true},
      {key: "co2-no-sube", text: "El CO2 está 320 ppm bajo su objetivo hace más de 1 h con la válvula pidiendo: ¿garrafa vacía, llave cerrada, regulador chico o la sala pierde?", age_s: 30, active: true},
      {key: "manual-perdido:vent", text: "Ventilador no volvió a manual (prendido) al reiniciar el master: no existe esa salida", age_s: 30, active: true},
      {key: "manual-sin-guardar", text: "No se pudieron guardar los manuales: si el master reinicia, puede faltar uno o volver uno ya soltado", age_s: 30, active: true},
      {key: "co2-no-sube", text: "El CO2 está en 380 ppm con la válvula pulsando: ¿garrafa vacía o llave cerrada?", age_s: 30, active: true},
      {key: "historial-sin-guardar", text: "El historial no se puede guardar en el disco: 35 filas en memoria; se perdió 1 fila", age_s: 30, active: true},
      {key: "aire:sin_respuesta", text: "El aire está en su mínima, 20 °C, y el canopy sigue en 22,7 °C; objetivo 22 °C", age_s: 30, active: true},
      {key: "historial-sin-guardar", text: "Se perdieron 2 filas del historial: la tarjeta SD no las aceptó y no entraron en la memoria", age_s: 30, active: true},
      {key: "raro/x", text: "Cosa rara del tablero: 3 de 7", age_s: 5, active: true},
    ];
    const stub = () => {
      history.replaceState = () => {};
      window.__errores = [];
      window.addEventListener("error", (e) => window.__errores.push(String(e.message)));
      window.addEventListener("unhandledrejection", (e) => window.__errores.push(String(e.reason?.message || e.reason)));
      localStorage.setItem("cp-web:idioma", JSON.stringify(window.__idiomaAvisos));
      const fetchReal = window.fetch.bind(window);
      window.fetch = async (url, opts) => {
        const ruta = new URL(url, document.baseURI).pathname;
        if (ruta !== "/cp/api/alerts") return fetchReal(url, opts);
        return new Response(JSON.stringify({active: window.__avisos, history: [], capacity: 128}), {status: 200, headers: {"Content-Type": "application/json"}});
      };
    };
    function abrir(idioma) {
      const frame = document.createElement("iframe");
      frame.hidden = true;
      frame.srcdoc = html.replace("<body>", "<body><script>window.__idiomaAvisos=" + JSON.stringify(idioma) +
        ";window.__avisos=" + JSON.stringify(avisos) + ";(" + stub.toString() + ")();<" + "/script>");
      document.body.appendChild(frame);
      frames.push(frame);
      return frame;
    }
    const diag = (frame) => " · errores: " + JSON.stringify(frame.contentWindow?.__errores || []) +
      " · #app: " + (frame.contentDocument?.querySelector("#app")?.textContent || "").slice(0, 300);
    try {
      const en = abrir("en");
      const docEn = await until(() => {
        const d = en.contentDocument;
        return d?.querySelector("#app")?.textContent.includes("Cosa rara del tablero") ? d : null;
      }, "avisos en inglés", 5000).catch((e) => { throw new Error(e.message + diag(en)); });
      const textoEn = docEn.querySelector("#app").textContent;
      assert(textoEn.includes("Clima sala no reading for 12 min"), "falta la traducción de sin lectura: " + textoEn);
      // Reencuadre (parte 4, punto 10): la luz de noche distingue la luz medida («Luz detectada…») de la salida
      // informada; cambia el texto, la aserción (que se traduzca entero) sigue igual.
      assert(textoEn.includes("Light detected at night for 86 min: clima-co2 reads 30000 lx"), "falta la traducción de luz nocturna");
      assert(textoEn.includes("High temperature: 31,5 °C in Canopy (alerts from 30 °C)"), "falta la traducción de temperatura alta");
      assert(textoEn.includes("did not turn on after its node restarted: it accepted the command 10 min ago and is still off"), "falta la traducción de lámparas que no prenden");
      assert(textoEn.includes("has not turned on for more than 10 min during light hours"), "falta la traducción de la luz apagada");
      assert(textoEn.includes("was turned off at the device: the light stays in maintenance until “Resume power”"), "falta la traducción de luz en mantenimiento");
      assert(textoEn.includes("Low temperature: 20,3 °C in Canopy (alerts below 20 °C, clears after 15 min above 20,5 °C)"), "falta la traducción de temperatura baja en espera");
      assert(textoEn.includes("CO2 has been 320 ppm below its target for over 1 h with the valve asking"), "falta la traducción del CO2 lejos del objetivo");
      assert(textoEn.includes("did not return to manual (on) after the master restarted"), "falta la traducción del manual que no volvió");
      assert(textoEn.includes("Manual orders could not be saved"), "falta la traducción de los manuales sin guardar");
      assert(textoEn.includes("CO2 is at 380 ppm with the valve pulsing: empty cylinder or closed tap?"), "falta la traducción de la garrafa vacía");
      assert(textoEn.includes("The history cannot be saved to the disk; rows in memory: 35; rows lost: 1"), "falta la traducción del historial sin guardar");
      assert(textoEn.includes("The air conditioner is at its minimum, 20 °C, and the canopy is still at 22,7 °C; target 22 °C"), "falta la traducción del aire en su mínima");
      assert(textoEn.includes("History rows lost: 2; the SD card did not take them and there was no room in memory"), "falta la traducción de las filas perdidas");
      assert(textoEn.includes("Cosa rara del tablero: 3 de 7"), "el aviso desconocido cambió: " + textoEn);
      assert(!textoEn.includes("Luz detectada en la noche") && !textoEn.includes("sin lectura hace"), "quedó castellano en inglés");

      const es = abrir("es");
      const docEs = await until(() => {
        const d = es.contentDocument;
        return d?.querySelector("#app")?.textContent.includes("Cosa rara del tablero") ? d : null;
      }, "avisos en castellano", 5000).catch((e) => { throw new Error(e.message + diag(es)); });
      const textoEs = docEs.querySelector("#app").textContent;
      assert(textoEs.includes("Clima sala sin lectura hace 12 min"), "en castellano cambió el aviso: " + textoEs);
      assert(!textoEs.includes("Light detected at night"), "se tradujo en castellano");
    } finally {
      for (const frame of frames) frame.remove();
      if (idiomaPrevio === null) localStorage.removeItem("cp-web:idioma");
      else localStorage.setItem("cp-web:idioma", idiomaPrevio);
    }
  });
