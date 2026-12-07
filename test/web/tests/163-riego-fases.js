  // API aislada y persistente: cada entrada vuelve a leer exactamente el último POST aceptado.
  const conProgramasFase = (fn, programas = null) => conRiego(async (fx) => {
    for (const k of Object.keys(drafts)) if (/^(zona:|fase-riego:)/.test(k)) delete drafts[k];
    fx.data["irrigation/programs"] = programas || {zones: [{zone: 1, enabled: true, unit: "s", flow_ml_min: 80, prime_s: 2,
      blocks: [{count: 2, amount: 10, start_min: 60, every_min: 60}]}]};
    fx.interceptar = (path, body) => {
      if (path === "irrigation/programs") { fx.data[path] = structuredClone(body); return fx.json({ok: true}); }
    };
    await abrir("riego-config");
    await fn(fx);
  });
  const programaZonaFase = () => {
    const zona = $('[data-zona="1"]');
    const editor = $('details.editor', zona); if (editor) editor.open = true;
    return zona;
  };
  const elegirProgramaFase = async (nombre) => {
    const antes = programaZonaFase();
    await elegir($('[data-programa-fase]'), nombre);
    await until(() => programaZonaFase() !== antes, "el programa " + nombre);
  };
  const cambiarModoRiegoFase = async (activo) => {
    const modo = $('[data-programa-por-fase]');
    assert(modo.checked !== activo, "el modo ya era " + activo);
    await clic(modo);
    assert(modo.checked === activo && pendiente(), "el cambio no quedó en el borrador");
    await clic(guardarPantalla());
    await until(() => !pendiente() && !modo.disabled, "el guardado del modo");
  };
  const guardarZonaFase = async () => {
    await clic($('button.guardar', programaZonaFase()));
    await until(() => !pendiente(), "el programa guardado");
  };

  await test("riego fases: fábrica general, copia independiente, persistencia y retención al apagar", () => conProgramasFase(async ({data, llamadas}) => {
    assert(!$('[data-programa-por-fase]').checked && !visible($('[data-programa-fase]')), "config vieja no arranca en general");
    await cambiarModoRiegoFase(true);
    const programas = data['irrigation/programs'];
    assert(programas.programs_by_phase && Object.keys(programas.phase_programs).length === data.phases.phases.length, "no copió cada fase");
    for (const p of data.phases.phases) assert(JSON.stringify(programas.phase_programs[p.name].zones) === JSON.stringify(programas.zones), "copia inicial distinta: " + p.name);
    await elegirProgramaFase('sin-luz');
    await escribir(campo(programaZonaFase(), 'Cantidad (s o ml por riego)'), 23);
    await elegir(campo(programaZonaFase(), 'Activo'), 'no');
    await guardarZonaFase();
    assert(data['irrigation/programs'].zones[0].blocks[0].amount === 10, "editó el general por alias");
    assert(data['irrigation/programs'].phase_programs.vege.zones[0].blocks[0].amount === 10, "editó otra fase por alias");
    await cambiarModoRiegoFase(false);
    assert(campo(programaZonaFase(), 'Cantidad (s o ml por riego)').value === '10', "apagar no volvió al general");
    assert(data['irrigation/programs'].phase_programs['sin-luz'].zones[0].enabled === false, "apagar borró el propio deshabilitado");
    await abrir('riego-config');
    await cambiarModoRiegoFase(true);
    await elegirProgramaFase('sin-luz');
    assert(campo(programaZonaFase(), 'Cantidad (s o ml por riego)').value === '23' && campo(programaZonaFase(), 'Activo').value === 'no', "recargar/reencender reemplazó el propio");
    assert(llamadas.filter((x) => x.path === 'irrigation/programs').length === 4, 'salieron guardados extra');
    assert(document.documentElement.scrollWidth <= innerWidth + 1, 'desborda a 390 px');
  }));

  await test("riego fases: cambiar de programa conserva borradores y la barra guarda cada alcance", () => conProgramasFase(async ({data}) => {
    await cambiarModoRiegoFase(true);
    await escribir(campo(programaZonaFase(), 'Cantidad (s o ml por riego)'), 31);
    await elegirProgramaFase('sin-luz');
    assert(campo(programaZonaFase(), 'Cantidad (s o ml por riego)').value === '10', 'filtró el borrador a otra fase');
    await clic($$('button', programaZonaFase()).find((b) => b.textContent === 'Agregar bloque'));
    assert($$('[data-bloque]', programaZonaFase()).length === 2, 'no permite bloques en propio');
    await elegirProgramaFase('vege');
    assert(campo(programaZonaFase(), 'Cantidad (s o ml por riego)').value === '31', 'perdió borrador al cambiar');
    await clic(guardarPantalla());
    await until(() => !pendiente(), 'todos los programas guardados');
    assert(data['irrigation/programs'].phase_programs.vege.zones[0].blocks[0].amount === 31, 'no guardó fase visible');
    assert(data['irrigation/programs'].phase_programs['sin-luz'].zones[0].blocks.length === 2, 'no guardó fase oculta');
    assert(!visible($('[data-parte="calibracion"]', programaZonaFase())) && !visible($('[data-parte="instalacion"]', programaZonaFase())), 'muestra calibración física en propio');
  }));

  await test("riego fases: activar y editar un programa antes de Guardar envía un solo pedido", () => conProgramasFase(async ({data, llamadas}) => {
    const modo = $('[data-programa-por-fase]');
    await clic(modo);
    assert(modo.checked && visible($('[data-programa-fase]')) && pendiente(), 'el switch no mostró su borrador');
    assert(!data['irrigation/programs'].programs_by_phase && llamadas.length === 0, 'tocar el interruptor cambió lo que rige');
    await escribir(campo(programaZonaFase(), 'Cantidad (s o ml por riego)'), 24);
    await clic(guardarPantalla());
    await until(() => !pendiente(), 'modo y programa guardados');
    assert(llamadas.length === 1 && llamadas[0].path === 'irrigation/programs', 'el modo se guardó aparte');
    assert(data['irrigation/programs'].programs_by_phase && data['irrigation/programs'].phase_programs.vege.zones[0].blocks[0].amount === 24,
      'el POST perdió el modo o el programa');
  }));

  await test("riego fases: un error conserva el borrador del switch y lo que rige", () => conProgramasFase(async (fx) => {
    const antes = JSON.stringify(fx.data['irrigation/programs']);
    fx.interceptar = (path) => path === 'irrigation/programs' ? fx.json({error: 'no se pudo guardar el modo'}, 503) : null;
    await clic($('[data-programa-por-fase]'));
    await clic(guardarPantalla());
    await until(() => $$('.toast').some((t) => t.textContent.includes('no se pudo guardar el modo')), 'error visible');
    assert($('[data-programa-por-fase]').checked && visible($('[data-programa-fase]')) && pendiente(), 'perdió el modo en borrador');
    assert(JSON.stringify(fx.data['irrigation/programs']) === antes, 'mutó config ante error');
  }));

  await test("riego fases: ACK tardío conserva edición posterior y el candado incluye el switch", () => conProgramasFase(async (fx) => {
    await cambiarModoRiegoFase(true);
    const input = campo(programaZonaFase(), 'Cantidad (s o ml por riego)');
    await escribir(input, 27);
    let soltar = null;
    fx.interceptar = (path, body) => path === 'irrigation/programs' ? new Promise((r) => {
      soltar = () => { fx.data[path] = structuredClone(body); r(fx.json({ok: true})); };
    }) : null;
    const antes = fx.llamadas.length;
    try {
      $('button.guardar', programaZonaFase()).click();
      await until(() => soltar, 'el POST retenido');
      await escribir(input, 39);
      await clic($('[data-programa-por-fase]'));
      assert($('[data-programa-por-fase]').checked && fx.llamadas.length === antes + 1, 'cruzó cambio de modo con POST');
      soltar();
      await until(() => fx.data['irrigation/programs'].phase_programs.vege.zones[0].blocks[0].amount === 27, 'el ACK');
      await sleep(40);
      assert(input.value === '39' && pendiente() && drafts[input.dataset.draft] === '39', 'ACK borró lo tipeado después');
    } finally { if (soltar) soltar(); }
  }));

  await test("riego fases: fallback ausente, nombres arbitrarios y tarjetas según programa efectivo", () => conProgramasFase(async ({data}) => {
    const base = structuredClone(data.phases.phases[0]);
    data.phases.phases.push({...base, name: '__proto__'});
    data['irrigation/programs'].programs_by_phase = true;
    data['irrigation/programs'].phase_programs = Object.fromEntries([['__proto__', {zones: [{...structuredClone(data['irrigation/programs'].zones[0])}]}]]);
    assert(Object.hasOwn(JSON.parse(JSON.stringify(data['irrigation/programs'])).phase_programs, '__proto__'), 'el fixture perdió el nombre al serializar');
    assert(nombreFase('__proto__') === '__proto__' && nombreFase('constructor') === 'Constructor', 'el nombre de fase leyó propiedades heredadas');
    await abrir('fases');
    const card = (nombre) => {
      const c = $$('details.fase').find((c) => $('h2', c)?.textContent === nombreFase(nombre));
      assert(c, 'no hay tarjeta para la fase ' + nombre);
      return c;
    };
    assert($('[data-fase-riego]', card('vege')).textContent === 'Riego: general', 'ausente no usa general');
    assert($('[data-fase-riego]', card('__proto__')).textContent === 'Riego: programa de esta fase', 'perdió nombre arbitrario');
    await abrir('riego-config');
    await elegirProgramaFase('sin-luz');
    assert(campo(programaZonaFase(), 'Cantidad (s o ml por riego)').value === '10', 'fallback no muestra general');
    await escribir(campo(programaZonaFase(), 'Cantidad (s o ml por riego)'), 19);
    await guardarZonaFase();
    assert(data['irrigation/programs'].zones[0].blocks[0].amount === 10 && data['irrigation/programs'].phase_programs['sin-luz'].zones[0].blocks[0].amount === 19, 'guardar fallback pisó general');
    assert(Object.hasOwn(data['irrigation/programs'].phase_programs, '__proto__'), 'serializar borró nombre arbitrario');
    await cambiarModoRiegoFase(false);
    await abrir('fases');
    assert($$('[data-fase-riego]').every((el) => el.textContent === 'Riego: general'), 'modo apagado sigue mostrando propio');
  }));

  await test("riego fases: instalación compartida sin borradores fantasma al guardar general y propio juntos", () => conProgramasFase(async ({data}) => {
    await cambiarModoRiegoFase(true);
    await escribir(campo(programaZonaFase(), 'Cantidad (s o ml por riego)'), 31);
    await elegirProgramaFase('');
    await escribir($('[data-campo="flow_ml_min"]', programaZonaFase()), 120);
    await escribir($('[data-campo="prime_s"]', programaZonaFase()), 3);
    await clic(guardarPantalla());
    await until(() => !pendiente(), 'el guardado combinado con calibración');
    const programas = data['irrigation/programs'];
    assert(programas.zones[0].flow_ml_min === 120 && programas.zones[0].prime_s === 3, 'no guardó instalación general');
    for (const p of Object.values(programas.phase_programs)) {
      const zona = p.zones.find((z) => z.zone === 1);
      assert(zona.flow_ml_min === 120 && zona.prime_s === 3, 'envió una instalación vieja en un propio');
    }
    await elegirProgramaFase('vege');
    assert(campo(programaZonaFase(), 'Cantidad (s o ml por riego)').value === '31', 'calibrar pisó los pulsos propios');
    assert(!pendiente(), 'actualizar instalación marcó el propio como editado');
    await abrir('fases');
    assert($$('[data-fase-riego]').every((el) => el.textContent === 'Riego: programa de esta fase'), 'las fases no reflejan el guardado');
    await abrir('riego-config');
    await elegirProgramaFase('vege');
    assert(!pendiente() && campo(programaZonaFase(), 'Cantidad (s o ml por riego)').value === '31', 'navegar cambió lo guardado');
  }));

  await test("riego fases: copia vieja usa instalación general y guardar con error conserva el borrador", () => conProgramasFase(async (fx) => {
    const p = fx.data['irrigation/programs'];
    p.programs_by_phase = true;
    p.phase_programs = {vege: {zones: [{...structuredClone(p.zones[0]), flow_ml_min: 0, prime_s: 99, unit: 'ml'}]}};
    await abrir('riego-config');
    await elegirProgramaFase('vege');
    assert(!pendiente(), 'los datos físicos viejos crearon cambios sin editar');
    assert($('[data-campo="unit"] option[value="ml"]', programaZonaFase()).disabled === false, 'ignoró el caudal general');
    const input = campo(programaZonaFase(), 'Cantidad (s o ml por riego)');
    await escribir(input, 24);
    const antes = JSON.stringify(fx.data['irrigation/programs']);
    fx.interceptar = (path) => path === 'irrigation/programs' ? fx.json({error: 'falló el programa propio'}, 503) : null;
    await clic($('button.guardar', programaZonaFase()));
    await until(() => $$('.toast').some((t) => t.textContent.includes('falló el programa propio')), 'el error del programa');
    assert(pendiente() && input.value === '24' && drafts[input.dataset.draft] === '24', 'el error descartó el borrador');
    assert(JSON.stringify(fx.data['irrigation/programs']) === antes, 'el error alteró la base guardada');
    fx.interceptar = (path, body) => {
      if (path === 'irrigation/programs') { fx.data[path] = structuredClone(body); return fx.json({ok: true}); }
    };
    await guardarZonaFase();
    const propio = fx.data['irrigation/programs'].phase_programs.vege.zones[0];
    assert(propio.blocks[0].amount === 24 && propio.flow_ml_min === 80 && propio.prime_s === 2, 'reintentar no usó instalación general');
  }));

  await test("fases: distingue riego sin configurar de un programa por fase", () => conProgramasFase(async ({data}) => {
    data['irrigation/programs'].programs_by_phase = true;
    data['irrigation/programs'].phase_programs = {vege: {zones: []}};
    await abrir('fases');
    assert($('[data-fase-riego]', $('[data-fase-editor="vege"]')).textContent === 'Riego: sin programa activo', 'una copia vacía figura como programa propio');
    data.devices.devices = [];
    await abrir('fases');
    assert($$('[data-fase-riego]').length === 0, 'sin riego instalado, las fases no dicen nada del riego');
  }));
