// Contratos de banda de la web sin navegador ni red. Uso: node test/controller_band_test.mjs
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { runInNewContext } from 'node:vm';
import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const Cuarto = require('../sitio/simu/cuarto.js');
function tramo(archivo, inicio, fin) {
  const s = readFileSync(new URL(archivo, import.meta.url), 'utf8');
  const a = s.indexOf(inicio), b = s.indexOf(fin, a);
  assert(a >= 0 && b > a, `No se encontró el bloque en ${archivo}`);
  return s.slice(a, b);
}
for (const idioma of ['es', 'en']) {
  const ctx = {
    L: (es, en) => idioma === 'es' ? es : en,
    conUnidad: (v, unidad) => `${v} ${unidad}`,
    nombreClave: (x) => x, nombrePunto: (x) => x, WHY: {in_band: 'in band'},
  };
  runInNewContext(tramo('../web/src/control.js', 'const estadoControl', 'const VARIABLES') +
    '\nthis.estadoControl = estadoControl;', ctx);
  assert.equal(ctx.estadoControl({why: 'demand', value: 0.96, target: 1}), idioma === 'es' ? 'bajo el objetivo' : 'below the target');
  assert.equal(ctx.estadoControl({why: 'demand', value: 1.04, target: 1}), idioma === 'es' ? 'sobre el objetivo' : 'above the target');
  assert.equal(ctx.estadoControl({why: 'demand', value: 1, target: 1}), 'demand');
  assert.equal(ctx.estadoControl({why: 'co2_wait'}), idioma === 'es' ? 'Mezclando' : 'Mixing');
  runInNewContext(tramo('../web/src/comun-app.js', 'const CO2_LECTURA_MIN', '// Diagnóstico') +
    tramo('../web/src/estado-avisos.js', 'function colorLectura', '// Un sensor de CO₂ sin calibrar') +
    '\nthis.colorLectura = colorLectura;', ctx);
  runInNewContext(tramo('../web/src/graficos-calculo.mjs', 'function tramosHisteresis', '// El total prendido') +
    tramo('../web/src/graficos-resumen.mjs', 'const textoHisteresisGrafico', '// Cuánto dato hay') +
    '\nthis.tramosHisteresis = tramosHisteresis;' +
    '\nthis.textoHisteresis = (z, variable) => textoHisteresisGrafico(this, z, variable);', ctx);
  const zona = (variable, outputs, target = 1, band = 0.1) => ctx.tramosHisteresis(variable, {segmentos: [{
    dia: true, desde: 0, hasta: 60, snapshot: {
      phase: {name: 'vege', day: {[variable]: target}}, controllers: [{
        variable, enabled: true, band, outputs, source: {points: ['clima']},
        targets: [{phase: 'vege', day: target}],
      }],
    },
  }]})[0];
  for (const direction of ['raises', 'lowers']) {
    const z = zona('temp', [{role: 'equipo', direction}]);
    assert.equal(z.abajo, 0.95);
    assert.equal(z.arriba, 1.05);
    const texto = ctx.textoHisteresis(z, 'temp');
    assert(texto.includes(direction === 'raises' ? '0.95 temp' : '1.05 temp'));
    const stop = direction === 'raises' ? 1.05 : 0.95;
    assert(texto.includes((idioma === 'es' ? 'apaga en ' : 'turns off at ') + stop + ' temp'));
  }
  // Medio ancho de la banda como verde (cualquier variable salvo la temperatura).
  for (const value of [0.95, 1, 1.05]) assert.equal(ctx.colorLectura('vpd', value, 1, {band: 0.1}).clase, 'ok');
  for (const value of [0.949, 1.051]) assert.equal(ctx.colorLectura('vpd', value, 1, {band: 0.1}).clase, 'warn');
  assert.equal(ctx.colorLectura('vpd', 1.2, 1, {band: 0.1}).clase, 'bad');
  // Temperatura (regla del dueño): verde hasta ±1 °C inclusive con cualquier banda; rojo pasando 3 °C
  // o el triple del medio ancho si es mayor. Así, con banda chica, no salta de verde a rojo.
  for (const value of [23, 24.05, 25]) assert.equal(ctx.colorLectura('temp', value, 24, {band: 0.1}).clase, 'ok');
  for (const value of [22.99, 25.01, 27]) assert.equal(ctx.colorLectura('temp', value, 24, {band: 0.1}).clase, 'warn');
  assert.equal(ctx.colorLectura('temp', 27.01, 24, {band: 0.1}).clase, 'bad');
  assert.equal(ctx.colorLectura('temp', 29, 24, {band: 4}).clase, 'warn');
  assert.equal(ctx.colorLectura('temp', 30.01, 24, {band: 4}).clase, 'bad');
  assert.equal(ctx.colorLectura('temp', 25, 24, null).clase, 'neutral'); // sin una banda confirmada
  for (const objetivo of [undefined, null, NaN, Infinity, -Infinity]) {
    for (const control of [null, {}, {band: 100}]) {
      for (const value of [400, 900, 1500]) {
        const lectura = ctx.colorLectura('co2', value, objetivo, control);
        assert.equal(lectura.clase, 'ok', 'CO2 sin objetivo en ' + value + ' ppm');
        assert.equal(lectura.texto, idioma === 'es' ? 'Nivel normal' : 'Normal level');
      }
    }
    for (const value of [399, 1501]) assert.equal(ctx.colorLectura('co2', value, objetivo).clase, 'bad');
    for (const value of [undefined, null, NaN, Infinity, -Infinity]) {
      const lectura = ctx.colorLectura('co2', value, objetivo);
      assert.equal(lectura.clase, 'warn');
      assert.equal(lectura.texto, idioma === 'es' ? 'Sin lectura' : 'No reading');
    }
  }
  // CO₂ comparte los bordes de la banda con el ambiente (banda 100 → 1150 a 1250).
  for (const [value, clase] of [[399, 'bad'], [400, 'warn'], [1149, 'warn'], [1150, 'ok'], [1200, 'ok'], [1250, 'ok'], [1251, 'warn'], [1400, 'warn'], [1500, 'warn'], [1501, 'bad']]) {
    const lectura = ctx.colorLectura('co2', value, 1200, {band: 100});
    assert.equal(lectura.clase, clase, 'CO2 con objetivo en ' + value + ' ppm');
    if (clase === 'ok') assert.equal(lectura.texto, idioma === 'es' ? 'En objetivo' : 'On target');
  }
  const gas = zona('co2', [{role: 'co2_valvula', direction: 'raises'}], 1200, 100);
  assert.equal(gas.abajo, 1150);
  assert.equal(gas.arriba, 1250);
  assert(ctx.textoHisteresis(gas, 'co2').includes(idioma === 'es' ? 'inicia pulsos desde 1150' : 'starts pulses from 1150'));
}

// El simulador conserva el estado al cruzar el objetivo, usando la misma secuencia que el test host.
function simulador(variable, direction, target, band) {
  return Cuarto.crear({
    ahora: new Date(2026, 0, 1, 12).getTime(), historiaH: 0, salidas: {},
    controladores: {controllers: [{id: 'prueba', variable, enabled: true, band,
      source: {points: ['fixture']}, targets: [{phase: 'vege', day: target, night: target}],
      outputs: [{role: 'prueba', direction}], pulse_s: variable === 'co2' ? 5 : 0, wait_s: 60}]},
    fases: {active: 'vege', phases: [{name: 'vege', lights_on: '00:00', light_minutes: 1440}]},
    programas: {zones: []}, primeS: 0, atajos: {shortcuts: []},
  });
}
for (const direction of ['raises', 'lowers']) {
  const c = simulador('rh', direction, 1, 0.1);
  const values = direction === 'raises' ? [0.96, 0.95, 1, 1.04, 1.05, 1] : [1.04, 1.05, 1, 0.96, 0.95, 1];
  for (const [i, value] of values.entries()) {
    c.lecturas['fixture/rh'] = value;
    c.hasta(c.t + 1000);
    assert.equal(c.controles[0].on[0], [false, true, true, true, false, false][i], `${direction} en ${value}`);
  }
}
const gas = simulador('co2', 'raises', 1200, 100);
for (const [value, on] of [[1151, false], [1150, true]]) {
  gas.lecturas['fixture/co2'] = value;
  gas.hasta(gas.t + 1000);
  assert.equal(gas.controles[0].on[0], on);
}
console.log('Banda web: colores, gráficos ES/EN y simulador RAISES/LOWERS/CO2 OK (sin red)');
