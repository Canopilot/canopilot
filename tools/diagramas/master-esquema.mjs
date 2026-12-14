// Master: ESP32-S3 y el módulo microSD por SPI. Estilo B. node tools/diagramas/master-esquema.mjs
// Pines: recipes/master.yaml (sd: cs_pin, mosi_pin, clk_pin, miso_pin) y recipes/master/README.md, «Cableado».
import { RED, t, guardar, lienzo, pie, pieAlto, leyenda, bloque, cable } from './estilo.mjs';

guardar('master-esquema', 'recipes/master/diagramas/esquema', () => {
  const W = 760, TOP = 84, FILAS = [160, 220, 270, 320, 370, 430], FIN = 460;
  const notas = [
    [t('VCC del módulo a 3V3; a 5 V sólo si el módulo tiene regulador.', 'Module VCC to 3V3; to 5 V only if the module has a regulator.')],
    [t('GPIO26-GPIO37 los toma la PSRAM octal: no los uses.', 'GPIO26-GPIO37 are taken by the octal PSRAM: do not use them.')],
    [t('La microSD es opcional: sin ella, la web muestra sólo las últimas horas.', 'The microSD is optional: without it, the web page shows only the last few hours.')],
  ];
  const H = FIN + 24 + pieAlto(notas);
  // [pin del S3, pin del módulo, red]
  const CABLES = [['3V3', 'VCC', RED.v3], ['GPIO10', 'CS', RED.sig], ['GPIO11', 'MOSI', RED.sig],
    ['GPIO12', 'CLK', RED.sig], ['GPIO13', 'MISO', RED.sig], ['GND', 'GND', RED.gnd]];

  const E = bloque({
    x: 150, y: TOP, w: 180, h: FIN - TOP, tono: 'esp', titulo: 'ESP32-S3 DevKitC-1', sub: t('(N16R8, por USB)', '(N16R8, on USB)'),
    der: CABLES.map(([n, , col], i) => [n, col, FILAS[i]]),
  });
  const M = bloque({
    x: 470, y: TOP, w: 170, h: FIN - TOP, tono: 'modulo', titulo: t('Módulo microSD', 'microSD module'), sub: '(SPI)',
    izq: CABLES.map(([, n, col], i) => [n, col, FILAS[i]]),
  });
  let s = E.fondo + M.fondo;
  CABLES.forEach(([a, b, col], i) => { s += cable(`M${E.pin(a).x} ${FILAS[i]}H${M.pin(b).x}`, col); });
  s += E.frente + M.frente;
  s += leyenda([[RED.v3, '3V3'], [RED.gnd, 'GND'], [RED.sig, t('Señal', 'Signal')]], { ancho: W, cols: 3, colW: 76, ultima: 66 });
  s += pie({ ancho: W, alto: H, notas, fuentes: t('Receta master › Cableado; master.yaml.', 'Master recipe › Wiring; master.yaml.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('Master: ESP32-S3 y microSD', 'Master: ESP32-S3 and microSD'),
    alt: t('Esquema del master: ESP32-S3 con el módulo microSD por SPI; CS en GPIO10, MOSI en GPIO11, CLK en GPIO12, MISO en GPIO13, VCC a 3V3 y GND a GND',
      'Master schematic: ESP32-S3 with the microSD module over SPI; CS on GPIO10, MOSI on GPIO11, CLK on GPIO12, MISO on GPIO13, VCC to 3V3 and GND to GND'),
  }, s);
});
