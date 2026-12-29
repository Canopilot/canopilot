// Cubre la acción previa a crear un
// virtual sin puntos y los ejemplos en los vacíos de Atajos y Tareas.
{
  await test("tras la primera lectura Estado ofrece medir, regular o preparar riego en contexto", async () => {
    const st = JSON.parse(JSON.stringify(await get("state")));
    st.room = "Sala-recorrido";
    st.sensors = [{key: "clima-opcional/temp", value: 24, age_s: 0}]; st.outputs = [];
    st.devices = {...st.devices, new: 0, silent: []};
    st.irrigation = {...st.irrigation, running: false};
    const clima = {id: "clima-opcional", kind: "clima", driver: "esphome", status: "confirmed", room: st.room,
      links: [{key: "clima-opcional/temp", entity: "sensor/Temperatura"}], settings: []};
    await conGets({state: st, devices: {devices: [clima]}}, async () => {
      await abrir("estado", true);
      const paso = $('[data-arranque-paso="asignar"]');
      assert(paso, "no reconoce la primera lectura");
      const recorridos = $("details[data-arranque-recorridos]", paso);
      assert(recorridos && !recorridos.open, "los destinos opcionales compiten con el primer paso");
      for (const href of ["#graficos", "#control/ambiente", "#riego-config/instalacion"])
        assert(recorridos.querySelector('a[href="' + href + '"]'), "falta recorrido " + href);
    });
  });

  await test("el sondeo de Aire incorpora y desvincula equipo sin perder borrador ni foco", async () => {
    const st = JSON.parse(JSON.stringify(await get("state")));
    Object.assign(st.aire, {equipment: null, output: "", device: ""});
    const original = window.setInterval;
    let tick;
    window.setInterval = (fn, ms, ...args) => { if (ms === STATE_MS) tick = fn; return original(fn, ms, ...args); };
    try {
      await conGets({state: st, devices: {devices: []}}, async () => {
        await abrir("aire", true);
        const paso = $("[data-aire-primer-paso]")?.closest("section");
        assert(paso && !paso.hidden, "falta el primer paso sin equipo");
        await clic($("[data-aire-desplegar]")); // Sin nodo IR, modo y consignas arrancan plegados
        const control = $('[data-aire-seccion="control"]'), modo = $("[data-aire-modo]", control);
        modo.value = "fixed"; modo.dispatchEvent(new Event("change", {bubbles: true}));
        const dia = campo(control, "Luces prendidas (°C)");
        await escribir(dia, "25"); dia.focus();
        st.aire.equipment = {device: "ir-opcional", assistant: true, configured: true};
        st.aire.output = "ir-opcional/aire"; st.aire.device = "ir-opcional";
        tick();
        await until(() => paso.hidden, "reconocer el equipo registrado");
        assert($('[data-aire-seccion="control"]') === control && control.isConnected && dia.value === "25" && modo.value === "fixed", "el alta rehízo el borrador");
        assert(document.activeElement === dia, "el alta perdió el foco");
        Object.assign(st.aire, {equipment: null, output: "", device: ""});
        tick();
        await until(() => !paso.hidden, "reconocer la desvinculación");
        assert($('[data-aire-seccion="control"]') === control && dia.value === "25" && modo.value === "fixed", "la desvinculación rehízo el borrador");
        assert(document.activeElement === dia, "la desvinculación perdió el foco");
      });
    } finally { window.setInterval = original; }
  });

  // Sin nodo IR, modo y consignas quedan plegados (nadie los recibe), pero a un toque.
  await test("Aire sin equipo guía a Equipos y conserva el control a un toque", async () => {
    const st = JSON.parse(JSON.stringify(await get("state")));
    Object.assign(st.aire, {equipment: null, output: "", device: ""});
    await conGets({state: st, devices: {devices: []}}, async () => {
      await abrir("aire", true);
      const paso = $('[data-aire-primer-paso][href="#dispositivos"]');
      assert(paso && visible(paso), "Aire sin equipo no guía a Equipos");
      assert(!visible($("[data-aire-modo]")), "Aire sin equipo muestra el modo sin nodo que lo reciba");
      const desplegar = $("[data-aire-desplegar]");
      assert(desplegar && visible(desplegar) && desplegar.getAttribute("aria-expanded") === "false", "falta desplegar modo y consignas");
      await clic(desplegar);
      assert(visible($("[data-aire-modo]")) && desplegar.getAttribute("aria-expanded") === "true", "Aire sin equipo perdió el control");
    });
  });

  await test("Integraciones sin soporte conserva su enlace y explica una alternativa", async () => {
    const s = JSON.parse(JSON.stringify(await get("settings")));
    s.mqtt = {supported: false};
    await conGets({settings: s}, async () => {
      await abrir("ajustes/integraciones", true);
      const seccion = $('[data-seccion-ajustes="integraciones"]');
      assert(seccion, "la ruta Integraciones desapareció sin soporte");
      assert(/no admite Zigbee2MQTT/.test(seccion.textContent), "no explica disponibilidad");
      assert(seccion.querySelector('a[href="#dispositivos"]'), "no ofrece conectar un equipo compatible");
      assert(!seccion.querySelector('input[data-campo="mqtt_host"]'), "ofrece editar una integración no soportada");
    });
  });

  await test("sin puntos un virtual propone conectar sensores y no deja un editor de virtual abierto", () => {
    const card = virtualsCard([], [], async () => {});
    assert(card.querySelector('[data-virtual-primer-paso][href="#dispositivos?alta=clima"]'), "falta conectar sensores como primer paso");
    assert(!card.querySelector("details.virtual[open]"), "un editor de virtual abierto compite con conectar un sensor");
    const agregar = [...card.querySelectorAll("button")].find((b) => /Agregar sensor virtual/.test(b.textContent));
    assert(agregar, "se perdió el alta de sensor virtual");
    agregar.click();
    assert(card.querySelector("details.virtual[open] input"), "no se puede preparar un virtual sin contacto");
  });

  await test("un virtual existente conserva el acceso al editor sin depender de puntos vivos", () => {
    const card = virtualsCard([{id: "promedio", name: "Canopia", op: "average", points: ["clima1", "clima2"]}], [], async () => {});
    const existente = card.querySelector('details.virtual[data-virtual-id="promedio"]');
    assert(existente && [...existente.querySelectorAll("input")].some((i) => i.value === "Canopia"), "la configuración existente quedó vacía o no está");
    assert(card.querySelector('[data-virtual-id="promedio"]'), "desapareció el virtual existente");
  });

  await test("Reglas, Atajos y Tareas vacíos explican un uso concreto", async () => {
    await conGets({rules: {rules: []}, shortcuts: {shortcuts: []}, tasks: {tasks: []}}, async () => {
      await abrir("control/reglas", true);
      assert(/Por ejemplo:.*temperatura/.test($("#app").textContent), "Reglas vacío no explica un caso de uso");
      await abrir("control/atajos", true);
      assert(/Por ejemplo:.*entrar a la sala/.test($("#app").textContent), "Atajos vacío no explica un caso de uso");
      await abrir("control/tareas", true);
      assert(/Por ejemplo:.*riego puntual/.test($("#app").textContent), "Tareas vacío no explica un caso de uso");
      assert([...$("#app").querySelectorAll("button")].some((b) => b.textContent === "Nueva tarea"), "se perdió Nueva tarea");
    });
  });
}
