  await test("clave de fábrica: el aviso queda arriba en todas las pantallas y no muestra la contraseña", async () => {
    const html = await (await fetch("/cp/")).text();
    const idiomaPrevio = localStorage.getItem("cp-web:idioma");
    const frames = [];
    const stub = () => {
      history.replaceState = () => {};
      localStorage.setItem("cp-web:idioma", JSON.stringify(window.__idiomaClave));
      window.pedidosClave = [];
      window.fetch = async (url) => {
        const ruta = new URL(url, document.baseURI).pathname;
        window.pedidosClave.push(ruta);
        const body = ruta === "/cp/api/state" ? {
          room: "cuarto", time: {valid: false}, sensors: [], outputs: [], devices: {total: 0, new: 0, silent: []}
        } : {};
        if (ruta === "/cp/api/state" && window.__fabrica !== "ausente") body.factory_password = window.__fabrica === true;
        return new Response(JSON.stringify(body), {status: 200, headers: {"Content-Type": "application/json"}});
      };
    };
    function abrir(idioma, fabrica) {
      const frame = document.createElement("iframe");
      frame.hidden = true;
      frame.srcdoc = html.replace("<body>", "<body><script>window.__idiomaClave=" + JSON.stringify(idioma) +
        ";window.__fabrica=" + JSON.stringify(fabrica) + ";(" + stub.toString() + ")();<" + "/script>");
      document.body.appendChild(frame);
      frames.push(frame);
      return frame;
    }
    function ir(frame, hash) {
      frame.contentWindow.location.hash = hash;
      frame.contentWindow.dispatchEvent(new frame.contentWindow.Event("hashchange"));
    }
    try {
      const es = abrir("es", true);
      const aviso = await until(() => {
        const el = es.contentDocument?.querySelector("#clave-fabrica");
        return el && !el.hidden ? el : null;
      }, "aviso de contraseña de fábrica", 3000);
      const doc = es.contentDocument;
      const app = doc.querySelector("#app");
      assert(aviso.textContent === "Usás contraseña de fábricaCambiarla", "texto: " + aviso.textContent);
      assert(aviso.querySelector('a[href="#ajustes"]')?.textContent === "Cambiarla", "falta el enlace a Ajustes");
      assert(!aviso.textContent.includes("canopilot"), "el aviso muestra la contraseña");
      assert(!app.contains(aviso) && (aviso.compareDocumentPosition(app) & Node.DOCUMENT_POSITION_FOLLOWING), "el aviso no está arriba de la pantalla");
      assert(app.dataset.pantalla === "estado", "no arrancó en Estado");
      for (const pantalla of ["riego", "ajustes"]) {
        ir(es, "#" + pantalla);
        assert(doc.querySelector("#app").dataset.pantalla === pantalla, "no cambió a " + pantalla);
        assert(!aviso.hidden && aviso.querySelector('a[href="#ajustes"]'), "el aviso se fue en " + pantalla);
        assert(!doc.querySelector("#app").contains(aviso), "el aviso entró en " + pantalla);
      }
      es.contentWindow.__fabrica = false;
      ir(es, "#estado");
      await until(() => aviso.hidden && aviso.textContent === "", "el aviso sigue después de cambiar la contraseña");
      assert(!doc.documentElement.innerHTML.includes('"factory_password":"canopilot"'), "se publicó la contraseña");

      const en = abrir("en", true);
      const avisoEn = await until(() => {
        const el = en.contentDocument?.querySelector("#clave-fabrica");
        return el && !el.hidden ? el : null;
      }, "aviso en inglés", 3000);
      assert(avisoEn.textContent === "Factory password in use.Change it", "texto en: " + avisoEn.textContent);
      assert(avisoEn.querySelector('a[href="#ajustes"]')?.textContent === "Change it", "falta el enlace a Settings");

      const ausente = abrir("es", "ausente");
      await until(() => ausente.contentDocument?.querySelector("#titulo")?.textContent === "cuarto", "no aplicó el estado sin el booleano", 3000);
      assert(ausente.contentDocument.querySelector("#clave-fabrica")?.hidden === true, "un booleano ausente mostró el aviso");
      const falso = abrir("es", false);
      await until(() => falso.contentDocument?.querySelector("#titulo")?.textContent === "cuarto", "no aplicó el estado con el booleano en falso", 3000);
      assert(falso.contentDocument.querySelector("#clave-fabrica")?.hidden === true, "factory_password false mostró el aviso");
    } finally {
      for (const frame of frames) frame.remove();
      if (idiomaPrevio === null) localStorage.removeItem("cp-web:idioma");
      else localStorage.setItem("cp-web:idioma", idiomaPrevio);
    }
  });
