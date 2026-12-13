// Clima: sensor de CO₂ (SCD por I²C o MH-Z19/S8 por UART) y buzzer de la alarma. Estilo B.
// node tools/diagramas/clima-esquema-co2.mjs. Pines: Nodos/Clima/clima.yaml (substitutions) y PINOUT.md, «UART» y «Buzzer».
import {
  RED, t, resalta, guardar, lienzo, pie, pieAlto, leyenda, texto, bloque, cable, rotulo, tierra, terminal,
} from './estilo.mjs';
import { alimentacion } from './piezas-esquema.mjs';

guardar('clima-esquema-co2', 'Nodos/Clima/diagramas/esquema-co2', () => {
  const W = 880, TOP = 84, MX = 420, MW = 210, XR = 648;
  const notas = [
    [t('Por UART va un solo sensor. Por I²C, el SCD30 y un SCD4x pueden ir juntos, en el mismo bus que los demás.',
      'Only one sensor on the UART. Over I²C, the SCD30 and an SCD4x can go together, on the same bus as the others.')],
    [t('El buzzer suena desde 5000 ppm y calla con todos debajo de 4000. En un ESP32-C3 cambian los pines: ver el PINOUT.',
      'The buzzer sounds from 5000 ppm and stops when all are below 4000. On an ESP32-C3 the pins change: see the PINOUT.')],
  ];
  const H = 536 + pieAlto(notas);

  const E = bloque({
    x: 160, y: TOP, w: 150, h: 518 - TOP, tono: 'esp', titulo: 'ESP32 WROOM-32', sub: '(devkit)',
    izq: [['3V3', RED.v3, 164], ['VIN', RED.v5, 196], ['GND', RED.gnd, 228]],
    der: [['GPIO21', RED.sda, 164], ['GPIO22', RED.scl, 196], ['GPIO32', RED.aux, 320], ['GPIO33', RED.aux, 352], ['GPIO18', RED.aux, 476]],
  });
  const SCD = bloque({
    x: MX, y: TOP, w: MW, h: 140, tono: 'sensor', titulo: 'SCD30/40/41', sub: '(I²C)',
    izq: [['SDA', RED.sda, 164], ['SCL', RED.scl, 196]], der: [['VCC', RED.v3, 164], ['GND', RED.gnd, 196]],
  });
  const MH = bloque({
    x: MX, y: 240, w: MW, h: 140, tono: 'sensor', titulo: t('MH-Z19 o S8', 'MH-Z19 or S8'), sub: t('(UART, 9600 baudios)', '(UART, 9600 baud)'),
    izq: [['RX', RED.aux, 320], ['TX', RED.aux, 352]], der: [['VCC', RED.v5, 320], ['GND', RED.gnd, 352]],
  });
  const BZ = bloque({
    x: MX, y: 392, w: MW, h: 118, tono: 'modulo', titulo: t('Buzzer activo', 'Active buzzer'), sub: t('(módulo de 3 pines)', '(3-pin module)'),
    izq: [['I/O', RED.aux, 476]], der: [['VCC', RED.carga, 462], ['GND', RED.gnd, 490]],
  });
  const al = alimentacion(E);
  let s = E.fondo + SCD.fondo + MH.fondo + BZ.fondo + al.fondo, frente = '';

  // GPIO → módulo, en línea recta: el TX del sensor va al GPIO33 (RX del ESP32) y su RX al GPIO32.
  for (const [g, q] of [['GPIO21', SCD.izq[0]], ['GPIO22', SCD.izq[1]], ['GPIO32', MH.izq[0]], ['GPIO33', MH.izq[1]], ['GPIO18', BZ.izq[0]]]) {
    const p = E.pin(g);
    s += cable(`M${p.x} ${p.y}H${q.x}`, p.col);
  }
  // Alimentación de cada módulo, a la derecha.
  for (const [M, txt, col, w] of [[SCD, '3V3', RED.v3, 40], [MH, '+5 V', RED.v5, 44]]) {
    const [v, g] = M.der;
    s += cable(`M${v.x} ${v.y}H${XR}`, col);
    frente += rotulo(XR, v.y, txt, col, w, 'izq');
    s += cable(`M${g.x} ${g.y}H${XR + 2}v12`, RED.gnd) + tierra(XR + 2, g.y + 12);
  }
  const [bv, bg] = BZ.der;
  s += cable(`M${bv.x} ${bv.y}H${XR - 4}`, RED.carga) + terminal(XR, bv.y);
  s += cable(`M${bg.x} ${bg.y}H${XR + 2}v12`, RED.gnd) + tierra(XR + 2, bg.y + 12);
  frente += texto(XR + 12, bv.y + 4.5, `${resalta('3V3', RED.v3)} ${t('o', 'or')} ${resalta('+5 V', RED.v5)}${t(', según el módulo', ', per the module')}`, { clase: 'car' });

  s += E.frente + SCD.frente + MH.frente + BZ.frente + al.frente + frente;
  s += leyenda([[RED.v5, '+5 V'], [RED.v3, '3V3'], [RED.gnd, 'GND'], [RED.sda, 'SDA'], [RED.scl, 'SCL'], [RED.aux, t('Señal', 'Signal')]],
    { ancho: W, cols: 3, colW: 80, ultima: 66 });
  s += pie({ ancho: W, alto: H, notas, fuentes: t('PINOUT de Clima y clima.yaml.', 'Climate sensor PINOUT and clima.yaml.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('Clima: CO₂ y buzzer (si van)', 'Climate sensor: CO₂ and buzzer (if fitted)'),
    alt: t('Esquema del CO₂ del Clima: SCD por I²C a 3V3 en GPIO21 y 22, MH-Z19 o S8 por UART en GPIO32 y 33 con +5 V, y buzzer en GPIO18',
      'Climate sensor CO₂ schematic: SCD over I²C at 3V3 on GPIO21 and 22, MH-Z19 or S8 over UART on GPIO32 and 33 with +5 V, and buzzer on GPIO18'),
  }, s);
});
