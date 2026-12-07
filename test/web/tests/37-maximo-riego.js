// Máximo de la zona en riego: sin dato, 0 s confirmado, equipo mudo y dos equipos con la misma entidad. Textos en segundos.
{
  const salidas = (...keys) => keys.map((key) => ({key, on: false, observed: false, manual: false}));
  const estado = (silent, keys) => (fx) => {
    fx.devices = {silent};
    fx.outputs = salidas(...keys);
    fx.irrigation = {...(fx.irrigation || {}), running: false, queue: [], test: null};
    fx.shortcut = {active: false, actions: []};
  };
  const dispositivo = (id, zona, settings) => ({id, driver: "esphome", status: "ok", last_seen_age_s: 2, settings,
    links: [{key: id + "/zona" + zona, role: "zona" + zona, entity: "switch/Zona " + zona}]});
  const programa = (zonas) => ({zones: zonas.map((zone) => ({zone, enabled: false, unit: "s", flow_ml_min: 0, prime_s: 0, blocks: [{count: 1, amount: 30, start_min: 60, every_min: 60}]}))});
  const max = (valor) => [{name: "Zona max abierta", entity: "number/zona_max", value: valor}];
  const avisoDe = (zona) => $("[data-aviso-max]", zona);
  const visibles = (raiz, re) => $$("p", raiz).filter((p) => !p.hidden && re.test(p.textContent));
  const regar = (zona) => $$("button", zona).find((b) => /^Regar(?: |$)/.test(b.textContent));
  const equipoDel = (a) => new URLSearchParams(a.getAttribute("href").split("?")[1] || "").get("equipo");

  // El aviso de zona max en 0 tiene «Cambiar máximo», no se repite, y el bloque se cuenta sin el paréntesis.
  await test("riego: el aviso de maximo en 0 trae Cambiar maximo y no se repite", async () => {
    await conEstado(estado([], ["riego/zona1"]), async () => {
      const zona = await until(() => $('[data-zona="1"]'), "la zona");
      const aviso = avisoDe(zona);
      assert(aviso && /Máximo de la zona: 0 s, no riega/.test(aviso.textContent), "falta el aviso de maximo en 0: " + zona.textContent);
      const dichos = visibles(zona, /no riega/);
      assert(dichos.length === 1, "el máximo 0 se dice más de una vez: " + dichos.map((p) => p.textContent).join(" | "));
      const boton = regar(zona);
      assert(boton && boton.disabled, "Regar quedo habilitado con el maximo en 0");
      assert(visibles(zona, /sin respuesta/).length === 0, "el 0 se frena por mudez: " + zona.textContent);
      const motivoCero = $("[data-bloqueo-regar]", zona);
      assert(!motivoCero || motivoCero.hidden, "el 0 se frena por otro bloqueo: " + (motivoCero && motivoCero.textContent));
      const enlace = $("a.btn", aviso);
      assert(enlace && enlace.textContent === "Cambiar máximo", "el botón dice: " + (enlace && enlace.textContent));
      assert(enlace.getAttribute("href").startsWith("#riego-config"), "no va a riego-config: " + enlace.getAttribute("href"));
      assert(equipoDel(enlace) === "riego", "el botón no lleva el equipo de la zona: " + enlace.getAttribute("href"));
      const sub = $(".fila-sub", zona);
      assert(sub && sub.textContent.includes("1 bloque") && !sub.textContent.includes("bloque(s)"), "el bloque: " + (sub && sub.textContent));
      assert(!sub.textContent.includes("riego(s)"), "el riego: " + sub.textContent);
    }, "riego-config", {
      devices: {devices: [dispositivo("riego", 1, max(0))]},
      programs: programa([1])
    });
  });

  // Sin ajuste publicado no es 0: dice «Máximo sin dato», no bloquea Regar y no ofrece Cambiar máximo (no hay campo que abrir).
  await test("riego: sin maximo publicado dice Máximo sin dato y no ofrece Cambiar máximo", async () => {
    await conEstado(estado([], ["riego/zona1"]), async () => {
      const zona = await until(() => $('[data-zona="1"]'), "la zona");
      const aviso = avisoDe(zona);
      assert(aviso && /Máximo sin dato/.test(aviso.textContent), "falta Máximo sin dato: " + zona.textContent);
      assert(!$("a.btn", aviso), "ofrece Cambiar máximo sin ajuste publicado");
      assert(!/0 (min|s)\b/.test(aviso.textContent), "dice 0 sin tener el dato: " + aviso.textContent);
      assert(visibles(zona, /no riega/).length === 0, "dice que no riega sin tener el dato: " + zona.textContent);
      const boton = regar(zona);
      assert(boton && !boton.disabled, "bloquea Regar sin dato: " + (boton && boton.title));
    }, "riego-config", {
      devices: {devices: [dispositivo("riego", 1, [])]},
      programs: programa([1])
    });
  });

  // Un máximo publicado sin valor (null) tampoco es 0: es sin dato, y como el ajuste existe, Cambiar máximo va a su equipo.
  await test("riego: maximo publicado sin valor no es 0 y Cambiar maximo va a su equipo", async () => {
    await conEstado(estado([], ["riego/zona1"]), async () => {
      const zona = await until(() => $('[data-zona="1"]'), "la zona");
      const aviso = avisoDe(zona);
      assert(aviso && /Máximo sin dato/.test(aviso.textContent), "falta Máximo sin dato: " + zona.textContent);
      assert(visibles(zona, /no riega/).length === 0, "dice que no riega sin valor: " + zona.textContent);
      const enlace = $("a.btn", aviso || zona);
      assert(enlace && equipoDel(enlace) === "riego", "el botón no lleva el equipo: " + (enlace && enlace.getAttribute("href")));
      const boton = regar(zona);
      assert(boton && !boton.disabled, "bloquea Regar sin valor: " + (boton && boton.title));
    }, "riego-config", {
      devices: {devices: [dispositivo("riego", 1, max(null))]},
      programs: programa([1])
    });
  });

  // Dos bloqueos confirmados (equipo mudo y máximo 0 s): se dicen los dos y Regar queda deshabilitado.
  await test("riego: equipo mudo y maximo 0 muestran los dos bloqueos", async () => {
    await conEstado(estado(["riego"], ["riego/zona1"]), async () => {
      const zona = await until(() => $('[data-zona="1"]'), "la zona");
      assert(visibles(zona, /sin respuesta/).length === 1, "falta el bloqueo del equipo mudo: " + zona.textContent);
      assert(visibles(zona, /Máximo de la zona: 0 s, no riega/).length === 1, "falta el máximo 0 en segundos: " + zona.textContent);
      const boton = regar(zona);
      assert(boton && boton.disabled, "Regar no quedo bloqueado");
    }, "riego-config", {
      devices: {devices: [dispositivo("riego", 1, max(0))]},
      programs: programa([1])
    });
  });

  // Equipo mudo sin ajuste: el máximo no se puede saber hasta que responda, y no se dice 0.
  await test("riego: equipo mudo sin maximo dice que el maximo aparece cuando responda", async () => {
    await conEstado(estado(["riego"], ["riego/zona1"]), async () => {
      const zona = await until(() => $('[data-zona="1"]'), "la zona");
      const aviso = avisoDe(zona);
      assert(aviso && /Máximo sin dato: aparece cuando el equipo responda/.test(aviso.textContent), "falta el aviso de maximo sin dato y mudo: " + zona.textContent);
      assert(visibles(zona, /no riega/).length === 0, "dice que no riega sin tener el dato: " + zona.textContent);
    }, "riego-config", {
      devices: {devices: [dispositivo("riego", 1, [])]},
      programs: programa([1])
    });
  });

  // Dos equipos con la misma entidad de máximo: cada Cambiar máximo lleva el deviceId de SU zona.
  await test("riego: dos equipos con la misma entidad de maximo: cada Cambiar maximo va a su equipo", async () => {
    await conEstado(estado([], ["riego/zona1", "riego2/zona2"]), async () => {
      const uno = await until(() => $('[data-zona="1"]'), "la zona 1");
      const dos = await until(() => $('[data-zona="2"]'), "la zona 2");
      const enlace1 = $("a.btn", avisoDe(uno) || uno);
      const enlace2 = $("a.btn", avisoDe(dos) || dos);
      assert(enlace1 && equipoDel(enlace1) === "riego", "la zona 1 no va a su equipo: " + (enlace1 && enlace1.getAttribute("href")));
      assert(enlace2 && equipoDel(enlace2) === "riego2", "la zona 2 no va a su equipo: " + (enlace2 && enlace2.getAttribute("href")));
    }, "riego-config", {
      devices: {devices: [dispositivo("riego", 1, max(0)), dispositivo("riego2", 2, max(0))]},
      programs: programa([1, 2])
    });
  });

  // El foco va al campo del equipo del link (no al primero que publica la entidad), con sus detalles abiertos.
  await test("riego: Cambiar maximo enfoca el campo del equipo elegido y abre sus detalles", async () => {
    await conEstado(estado([], ["riego/zona1", "riego2/zona2"]), async () => {
      const campo = await until(() => {
        const a = document.activeElement;
        return a && a.dataset && a.dataset.campo === "number/zona_max" ? a : null;
      }, "el foco en el campo de maximo", 4000);
      const tarjeta = campo.closest("[data-device-id]");
      assert(tarjeta && tarjeta.dataset.deviceId === "riego2", "el foco cayo en " + (tarjeta && tarjeta.dataset.deviceId));
      for (let d = campo.parentElement; d && d !== document.body; d = d.parentElement) {
        if (d.tagName === "DETAILS") assert(d.open, "queda cerrado un detalle del campo: " + d.className);
      }
    }, "riego-config?campo=zona-max&equipo=riego2", {
      devices: {devices: [dispositivo("riego", 1, max(0)), dispositivo("riego2", 2, max(0))]},
      programs: programa([1, 2])
    });
  });

  // Misma zona en dos equipos. irrigation.outputs nombra la válvula del master: máximo, mudez y Cambiar máximo son de esa.
  const dosZona1 = (primero, segundo) => ({devices: [primero, segundo]});
  const conValvula = (outputs, devices, fn) => conEstado((fx) => {
    fx.devices = {silent: []};
    fx.outputs = salidas("riego/zona1", "riego2/zona1");
    fx.irrigation = {...(fx.irrigation || {}), running: false, queue: [], test: null, outputs};
    fx.shortcut = {active: false, actions: []};
  }, fn, "riego-config", {devices, programs: programa([1])});
  const enlaceDe = (zona) => $("a.btn", avisoDe(zona) || zona);

  await test("riego: la valvula que publica el master bloquea el 0 y Cambiar maximo va a ese equipo", async () => {
    const devices = dosZona1(dispositivo("riego", 1, max(0)), dispositivo("riego2", 1, max(300)));
    await conValvula(["riego/zona1"], devices, async () => {
      const zona = await until(() => $('[data-zona="1"]'), "la zona");
      const boton = regar(zona);
      assert(boton && boton.disabled, "Regar quedo habilitado: gano el maximo del otro equipo");
      assert(visibles(zona, /sin respuesta/).length === 0, "el 0 se frena por mudez: " + zona.textContent);
      assert(visibles(zona, /0 s, no riega/).length === 1, "falta el aviso de 0 s: " + zona.textContent);
      const enlace = enlaceDe(zona);
      assert(enlace && equipoDel(enlace) === "riego", "Cambiar maximo no va a la valvula publicada: " + (enlace && enlace.getAttribute("href")));
      await clic(enlace);
      const campo = await until(() => {
        const a = document.activeElement;
        return a && a.dataset && a.dataset.campo === "number/zona_max" ? a : null;
      }, "el foco en el campo de maximo", 4000);
      const tarjeta = campo.closest("[data-device-id]");
      assert(tarjeta && tarjeta.dataset.deviceId === "riego", "el foco cayo en " + (tarjeta && tarjeta.dataset.deviceId));
    });
  });

  // La clave publicada no es la primera de la lista: si se tomara la primera, el 300 habilitaria Regar.
  await test("riego: con el orden invertido sigue la valvula que publica el master", async () => {
    const devices = dosZona1(dispositivo("riego2", 1, max(300)), dispositivo("riego", 1, max(0)));
    await conValvula(["riego/zona1"], devices, async () => {
      const zona = await until(() => $('[data-zona="1"]'), "la zona");
      const boton = regar(zona);
      assert(boton && boton.disabled, "Regar quedo habilitado: se uso el primer equipo y no la clave publicada");
      assert(visibles(zona, /sin respuesta/).length === 0, "el 0 se frena por mudez: " + zona.textContent);
      const enlace = enlaceDe(zona);
      assert(enlace && equipoDel(enlace) === "riego", "Cambiar maximo no va a la clave publicada: " + (enlace && enlace.getAttribute("href")));
    });
  });

  // Sin claves en irrigation.outputs, la primera salida del listado (el first_of del master).
  await test("riego: si el master no publica clave usa la primera salida", async () => {
    const devices = dosZona1(dispositivo("riego", 1, max(0)), dispositivo("riego2", 1, max(300)));
    await conValvula([], devices, async () => {
      const zona = await until(() => $('[data-zona="1"]'), "la zona");
      const boton = regar(zona);
      assert(boton && boton.disabled, "Regar quedo habilitado: se uso la ultima salida");
      assert(visibles(zona, /sin respuesta/).length === 0, "el 0 se frena por mudez: " + zona.textContent);
      const enlace = enlaceDe(zona);
      assert(enlace && equipoDel(enlace) === "riego", "Cambiar maximo no va a la primera salida: " + (enlace && enlace.getAttribute("href")));
    });
  });

  // Mudo es el de la válvula efectiva, aunque el otro equipo con el mismo rol responda.
  await test("riego: el equipo efectivo mudo bloquea aunque el duplicado responda", async () => {
    const devices = dosZona1(dispositivo("riego", 1, max(300)), dispositivo("riego2", 1, max(300)));
    await conEstado((fx) => {
      fx.devices = {silent: ["riego"]};
      fx.outputs = salidas("riego/zona1", "riego2/zona1");
      fx.irrigation = {...(fx.irrigation || {}), running: false, queue: [], test: null, outputs: ["riego/zona1"]};
      fx.shortcut = {active: false, actions: []};
    }, async () => {
      const zona = await until(() => $('[data-zona="1"]'), "la zona");
      const boton = regar(zona);
      const motivo = $("[data-bloqueo-regar]", zona);
      assert(boton && boton.disabled, "Regar quedo habilitado con la valvula efectiva muda");
      assert(motivo && !motivo.hidden && /sin respuesta/.test(motivo.textContent), "falta el motivo de mudez: " + (motivo && motivo.textContent));
      assert(visibles(zona, /no riega/).length === 0, "confunde la mudez con el maximo 0: " + zona.textContent);
    }, "riego-config", {devices, programs: programa([1])});
  });

  // Regar 1 min usa el mismo bloqueo que Ahora: una prueba en curso lo frena, con el motivo a la vista.
  await test("riego: Regar 1 min se bloquea con prueba en curso", async () => {
    await conEstado((fx) => {
      fx.devices = {silent: []};
      fx.outputs = salidas("riego/zona1");
      fx.irrigation = {...(fx.irrigation || {}), running: false, queue: [], test: {kind: "zone", zone: 1, remaining_s: 10}, outputs: ["riego/zona1"]};
      fx.shortcut = {active: false, actions: []};
    }, async () => {
      const zona = await until(() => $('[data-zona="1"]'), "la zona");
      const boton = regar(zona);
      const motivo = $("[data-bloqueo-regar]", zona);
      assert(boton && boton.disabled, "Regar 1 min quedo habilitado con una prueba");
      assert(motivo && !motivo.hidden && /prueba en curso/.test(motivo.textContent), "falta el motivo: " + (motivo && motivo.textContent));
      assert(visibles(zona, /no riega/).length === 0, "confunde la prueba con el maximo 0: " + zona.textContent);
    }, "riego-config", {
      devices: {devices: [dispositivo("riego", 1, max(300))]},
      programs: programa([1])
    });
  });

  // El máximo nuevo llega en el próximo GET /devices, sin salir de la pantalla.
  await test("riego: otro maximo publicado habilita Regar sin salir", async () => {
    const ms0 = STATE_MS;
    STATE_MS = 80;
    const equipos = {devices: [dispositivo("riego", 1, max(0))]};
    try {
      await conEstado((fx) => {
        fx.devices = {silent: []};
        fx.outputs = salidas("riego/zona1");
        fx.irrigation = {...(fx.irrigation || {}), running: false, queue: [], test: null, outputs: ["riego/zona1"]};
        fx.shortcut = {active: false, actions: []};
      }, async () => {
        const zona = await until(() => $('[data-zona="1"]'), "la zona");
        assert(regar(zona) && regar(zona).disabled, "no arranco bloqueado con el maximo en 0");
        equipos.devices[0].settings[0].value = 300;
        const lista = await until(() => {
          const z = $('[data-zona="1"]');
          const b = z && regar(z);
          return b && !b.disabled ? z : null;
        }, "Regar habilitado tras el maximo nuevo", 4000);
        assert(visibles(lista, /no riega/).length === 0, "siguio diciendo que no riega: " + lista.textContent);
        assert(!/Máximo sin dato/.test(lista.textContent), "paso a sin dato: " + lista.textContent);
      }, "riego-config", {devices: equipos, programs: programa([1])});
    } finally { STATE_MS = ms0; }
  });

  // Sin dato y mudo no es 0. Cuando el equipo publica el número y responde, el bloqueo se va en el tick.
  await test("riego: cuando el maximo deja de ser sin dato y el equipo responde se habilita Regar", async () => {
    const ms0 = STATE_MS;
    STATE_MS = 80;
    const eq = dispositivo("riego", 1, []);
    const equipos = {devices: [eq]};
    try {
      await conEstado((fx) => {
        fx.devices = {silent: ["riego"]};
        fx.outputs = salidas("riego/zona1");
        fx.irrigation = {...(fx.irrigation || {}), running: false, queue: [], test: null, outputs: ["riego/zona1"]};
        fx.shortcut = {active: false, actions: []};
      }, async (fx) => {
        const zona = await until(() => $('[data-zona="1"]'), "la zona");
        const aviso = avisoDe(zona);
        assert(aviso && /Máximo sin dato: aparece cuando el equipo responda/.test(aviso.textContent), "falta el sin dato mudo: " + zona.textContent);
        assert(visibles(zona, /no riega/).length === 0, "trata el sin dato como 0: " + zona.textContent);
        assert(regar(zona) && regar(zona).disabled, "Regar quedo habilitado con el equipo mudo");
        eq.settings = max(300);
        fx.devices.silent = [];
        const lista = await until(() => {
          const z = $('[data-zona="1"]');
          const b = z && regar(z);
          return b && !b.disabled && !/Máximo sin dato/.test(z.textContent) ? z : null;
        }, "Regar habilitado cuando el equipo responde con maximo", 4000);
        assert(visibles(lista, /no riega/).length === 0, "al responder dijo que no riega: " + lista.textContent);
      }, "riego-config", {devices: equipos, programs: programa([1])});
    } finally { STATE_MS = ms0; }
  });
}
