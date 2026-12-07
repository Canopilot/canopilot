  const cargarPlantillaTest = async (contenido) => {
    const input = $('[data-archivo-ciclo]');
    Object.defineProperty(input, 'files', {configurable: true, value: [new File([contenido], 'ciclo.json', {type: 'application/json'})]});
    input.dispatchEvent(new Event('change', {bubbles: true}));
    await until(() => visible($('[data-confirmar-plantilla]')) || $('[data-error-plantilla]').textContent, 'validación de plantilla');
  };
  await test('plantilla ciclo: archivo inválido y versión desconocida conservan el plan', async () => {
    const before = await get('cycle/template');
    await abrir('fases'); $('[data-plantilla-ciclo]').open = true;
    await cargarPlantillaTest('{');
    assert(!visible($('[data-confirmar-plantilla]')), 'permite confirmar JSON inválido');
    await cargarPlantillaTest(JSON.stringify({...before, version: 99}));
    assert(/versión/.test($('[data-error-plantilla]').textContent), 'error sin versión');
    assert(JSON.stringify(await get('cycle/template')) === JSON.stringify(before), 'mutó al validar');
  });
  await test('plantilla ciclo: resumen, confirmación e ida vuelta del plan real', async () => {
    const before = await get('cycle/template');
    await abrir('fases'); $('[data-plantilla-ciclo]').open = true;
    assert($('[data-exportar-ciclo]').textContent === 'Exportar ciclo', 'falta exportar');
    await cargarPlantillaTest(JSON.stringify(before));
    const resumen = $('[data-resumen-plantilla]').textContent;
    for (const p of before.phases) assert(resumen.includes(p.name), 'no resume ' + p.name);
    assert(resumen.includes('sin fecha de inicio'), 'no explica el inicio manual');
    assert(document.documentElement.scrollWidth <= innerWidth + 1, 'desborda 390 px');
    const vieja = $('[data-confirmar-plantilla]'); await clic(vieja);
    await until(() => $('[data-confirmar-plantilla]') !== vieja, 'importación confirmada');
    assert(JSON.stringify(await get('cycle/template')) === JSON.stringify(before), 'ida vuelta cambió el plan');
    const phases = await get('phases');
    assert(!phases.scheduled && !phases.cycle.length && phases.phases.every((p) => !p.started_on), 'arrancó el ciclo');
  });
