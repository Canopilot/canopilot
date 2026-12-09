  // El aviso de DIM sin relé (links[].warning) y el bloqueo de una orden (command.block) los publica el
  // master; la web no los deduce de la sala ni del texto de la causa.
  const f272Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();
  await test("equipo: el aviso de DIM sin relé es el que publica el master, no el que deduce la web", async () => {
    const dim = (extra) => c13Pot([{entity: "light/Luces dim", key: "pot13/luz", role: "luz", label: "", ...extra}]);
    const avisada = c13Tarjeta(dim({warning: "no_power_relay"}), {id: "cuarto", prime_s: [], light_power_key: "pot13/lamparas"});
    try {
      const avisos = $$("[data-avisos-equipo] li", avisada).map(f272Texto);
      assert(avisos.length === 1 && /· Sin relé de alimentación$/.test(avisos[0]), "sin el aviso del master: " + JSON.stringify(avisos));
    } finally { avisada.remove(); }
    const callada = c13Tarjeta(dim({}), {id: "cuarto", prime_s: [], light_power_key: ""});
    try {
      assert(!$("[data-avisos-equipo]", callada), "la web deduce el aviso sin que el master lo publique");
    } finally { callada.remove(); }
  });

  await test("luces: «Bloqueo:» sale del código del master, no del texto de la causa", async () => {
    const pintar = (command) => {
      const el = h("dl", {});
      pintarCadenaLuces(el, {st: {light: {state: "off", power: {key: "pot/alim"}}, outputs: [{key: "pot/alim", command}]}, sala: {}, devices: [], data: {}});
      return f272Texto($('[data-cadena="proximo"]', el));
    };
    const corte = pintar({on: false, cause: "corte pendiente (horario)", block: "pending_off"});
    assert(/Bloqueo: corte pendiente$/.test(corte), "con el código del master: " + corte);
    const regla = pintar({on: false, cause: "regla:interlock-del-pasillo"});
    assert(!/Bloqueo/.test(regla), "la web lee un bloqueo en el nombre de una regla: " + regla);
  });

  // El texto viejo de «Luz en la noche» sigue en el historial restaurado y también se traduce.
  await test("avisos: la luz de noche con el texto anterior también se traduce", async () => {
    for (const viejo of ["Luz prendida en la noche hace 12 min: Sala marca 40 lx", "Luz prendida en la noche hace 7 min: Lámparas prendida"])
      assert(TRADUCCIONES_AVISOS.some(({re}) => re.test(viejo)), "sin traducción: " + viejo);
  });
