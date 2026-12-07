  const ux05Equipo = (id, links) => ({id, label: "Potencia", driver: "esphome", kind: "potencia", status: "confirmed",
    host: "192.0.2.45", port: 80, links, seen: links.map((l) => l.entity), settings: []});
  const ux05Canal = {key: "cp-potencia/salida_11", entity: "switch/Salida 11", role: "co2_valvula", label: "Valvula CO2"};
  const ux05Legada = {key: "cp-potencia/co2_valvula", entity: "switch/Valvula CO2", role: ""};
  const ux05Unica = {key: "cp-potencia/luz", entity: "light/Dimmer", role: "luz", label: "Dimmer"};
  const ux05Salidas = [ux05Canal, ux05Legada];
  const ux05Dispositivos = [ux05Equipo("cp-potencia", [...ux05Salidas, ux05Unica])];
  const ux05Nombres = ["Valvula CO2 (Potencia) · Salida 11", "Valvula CO2 (Potencia) · switch/Valvula CO2"];
  const ux05Estado = (fx, devices = ux05Dispositivos) => {
    fx.outputs = devices.flatMap((d) => d.links.map(({key}) => ({key, on: false,
      observed: key !== ux05Unica.key, owner: key === ux05Canal.key ? "controller" : "", cause: ""})));
  };
  const ux05Opcion = (selector, key) => [...selector.options].find((opt) => opt.value === key)?.textContent;
  const ux05Rotulos = (leer, esperados = ux05Nombres) => {
    const vistos = ux05Salidas.map(({key}) => leer(key));
    assert(vistos.join(" | ") === esperados.join(" | "), "rótulos: " + vistos.join(" | "));
  };

  await test("Control lee el catálogo antes de rotular los dos destinos", async () => {
    equiposRotulos = [];
    const f0 = window.fetch;
    const devices = new Promise((resolve) => setTimeout(() => resolve({devices: ux05Dispositivos}), 180));
    window.fetch = (u, o) => String(u).endsWith("/cp/api/devices")
      ? devices.then((data) => new Response(JSON.stringify(data))) : f0(u, o);
    try {
      await conEstado((fx) => ux05Estado(fx), async () => {
        const fila = (key) => $(`.quien-lista [data-salida="${key}"]`);
        await until(() => fila(ux05Canal.key), "las salidas de Control");
        const nombre = (key) => $("[data-nombre-salida]", fila(key))?.textContent;
        ux05Rotulos(nombre);
        assert(nombre(ux05Unica.key) === "Dimmer", "la salida única recibió un sufijo");
      }, "controladores");
    } finally { window.fetch = f0; }
  });

  // Luces › Alimentación ya no ofrece co2_valvula (sólo salidas que alimentan luz), así que no entra en esta comparación.
  await test("Tareas y Reglas ofrecen los mismos nombres con los valores literales", async () => {
    await conEstado((fx) => ux05Estado(fx), async () => {
      await abrir("control/tareas");
      await nuevaTarea();
      ux05Rotulos((key) => ux05Opcion(campo($(".tareas-editor"), "Salida"), key));
      await abrir("reglas");
      const regla = partEditor({kind: "switch", output: ux05Legada.key, on: false, minutes: 2}, DO, "", null, validator(), "hacer");
      ux05Rotulos((key) => ux05Opcion(campo(regla.el, "Equipo"), key));
      assert(regla.collect().output === ux05Legada.key, "el selector de Reglas sustituyó la clave");
    }, "luces", {devices: {devices: ux05Dispositivos}});
  });

  await test("cada aviso nombra su salida y enfoca su entidad sin enviar órdenes", async () => {
    const f0 = window.fetch, posts = [];
    window.fetch = (u, o) => o?.method === "POST"
      ? (posts.push(String(u)), Promise.resolve(new Response('{}'))) : f0(u, o);
    try {
      await conEstado((fx) => ux05Estado(fx), async () => {
        const enlace = (key) => $(`[data-aviso="salida-distinta:${key}"] a`);
        ux05Rotulos((key) => enlace(key)?.closest("[data-aviso]")?.textContent.split(": Estado reportado")[0]);
        for (const {key} of ux05Salidas) {
          enlace(key).click();
          await until(() => document.activeElement?.dataset.outputKey === key, "foco de " + key);
          await abrir("estado");
        }
        assert(posts.length === 0, "hubo POST al seguir un aviso: " + posts.join(", "));
      }, "estado", {devices: {devices: ux05Dispositivos}});
    } finally { window.fetch = f0; }
  });

  await test("dos equipos con el mismo alias se distinguen por su ID y mantienen el sufijo local", async () => {
    const otro = {...ux05Canal, key: "otra-potencia/salida_11"};
    const devices = [...ux05Dispositivos, ux05Equipo("otra-potencia", [otro])];
    // Luces › Alimentación ya no ofrece co2_valvula: la comparación se hace en el selector de Equipo de Reglas.
    await conEstado((fx) => ux05Estado(fx, devices), () => {
      const regla = partEditor({kind: "device", output: ux05Canal.key, state: "on"}, WHEN, "", null, null, "cuando");
      const leer = (key) => ux05Opcion(campo(regla.el, "Equipo"), key);
      ux05Rotulos(leer, ["Valvula CO2 (Potencia · cp-potencia) · Salida 11", "Valvula CO2 (Potencia · cp-potencia) · switch/Valvula CO2"]);
      assert(leer(otro.key) === "Valvula CO2 (Potencia · otra-potencia)", "el segundo equipo dice " + leer(otro.key));
      assert(leer(ux05Unica.key) === "Dimmer", "el alias repetido afectó a la salida única");
    }, "reglas", {devices: {devices}});
  });

  await test("dos entidades con el mismo nombre de canal recurren a sus claves", () => {
    const links = [
      {key: "p/a/rele", entity: "switch/Canal", label: "Foco"},
      {key: "p/b/rele", entity: "light/Canal", label: "Foco"},
    ];
    const devices = [ux05Equipo("p", links)], nombres = nombresSalidas(links, devices);
    assert(links.every(({key}) => nombres.get(key) === "Foco (Potencia) · " + key), "rótulos: " + [...nombres.values()].join(" | "));
    assert(nombresSalidas([links[0]], devices).get(links[0].key) === nombres.get(links[0].key), "al filtrar salidas cambió el rótulo");
  });

  await test("Otro conserva el grupo por título con miembros distinguibles del mismo equipo", async () => {
    const links = [ux05Canal, ux05Legada].map((l) => ({...l, role: "otro", label: "Far Red"}));
    const devices = [ux05Equipo("cp-potencia", links)];
    await conEstado((fx) => ux05Estado(fx, devices), () => {
      const individual = partEditor({kind: "device", output: ux05Canal.key, state: "on"}, WHEN, "", null, null, "cuando");
      ux05Rotulos((key) => ux05Opcion(campo(individual.el, "Equipo"), key), ["Far Red (Potencia) · Salida 11", "Far Red (Potencia) · Valvula CO2"]);
      const grupo = partEditor({kind: "switch", group: "Far Red", on: true, minutes: 2}, DO, "", null, validator(), "hacer");
      const selector = campo(grupo.el, "Equipo"), accion = grupo.collect();
      assert(selector.selectedOptions[0].textContent === "Far Red (2 salidas)", "rótulo del grupo: " + selector.selectedOptions[0].textContent);
      assert(accion.group === "Far Red" && !Object.hasOwn(accion, "output"), "acción: " + JSON.stringify(accion));
    }, "reglas", {devices: {devices}});
  });

  await test("las órdenes conservan su clave y el historial separa los dos eventos", async () => {
    const f0 = window.fetch, manuales = [];
    window.fetch = (u, o) => String(u).endsWith("/cp/api/manual") && o?.method === "POST"
      ? (manuales.push(JSON.parse(o.body)), Promise.resolve(new Response('{}'))) : f0(u, o);
    try {
      await conEstado((fx) => ux05Estado(fx), async () => {
        for (const {key} of ux05Salidas) {
          const off = await until(() => $(`[data-output-key="${key}"] button[data-modo="OFF"]`), "botón OFF de " + key);
          await clic(off);
          await until(() => manuales.some((o) => o.output === key && o.on === false), "OFF de " + key);
        }
        assert(manuales.map((o) => o.output).join() === ux05Salidas.map((l) => l.key).join(), "órdenes: " + JSON.stringify(manuales));
        const inicio = 1760000000;
        const eventos = ux05Salidas.map(({key}, i) => [inicio + i + 1, key, "on", "", "command"]);
        const carriles = new Map(graficosApp.utilidades.carrilesDe(eventos, ux05Salidas, [], {from: inicio, to: inicio + 60, hours: 1}, 0));
        const inicios = ux05Nombres.map((n) => carriles.get(n + " (orden enviada)")?.tramos[0]?.desde);
        assert(inicios[0] === inicio + 1 && inicios[1] === inicio + 2, "carriles: " + [...carriles.keys()].join(" | "));
      }, "dispositivos", {devices: {devices: ux05Dispositivos}});
    } finally { window.fetch = f0; }
  });
