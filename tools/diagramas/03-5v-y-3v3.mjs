// 5 V y 3,3 V en un Clima: el devkit con 5 V en VIN y 3V3 de salida; el sensor I²C a 3V3 y el DHT a 5 V por el BSS138.
// Estilo B (esquema). node tools/diagramas/03-5v-y-3v3.mjs
import { C, RED, t, guardar, lienzo, pie, pieAlto, leyenda, texto, bloque, cable, tierra, rotulo } from './estilo.mjs';

guardar('03-5v-y-3v3', 'aprender/img/03-5v-y-3v3', () => {
  const W = 860;
  const R1 = 170, R2 = 230, R3 = 362;            // filas: VIN/GPIO21, 3V3/GPIO22, GND/GPIO4
  const notas = [[
    t('El devkit recibe 5 V en VIN y su regulador da 3,3 V en el pin 3V3, que es una salida.',
      'The devkit takes 5 V on VIN, and its regulator gives 3.3 V on the 3V3 pin, which is an output.'),
    t('Del lado de los GPIO, nunca más de 3,3 V: el DATA del DHT cruza por el BSS138.',
      'On the GPIO side, never more than 3.3 V: the DHT DATA line crosses through the BSS138.'),
  ]];
  const H = 512 + pieAlto(notas);

  const E = bloque({
    x: 160, y: 96, w: 180, h: 306, tono: 'esp', titulo: 'ESP32 WROOM-32', sub: '(devkit)',
    izq: [['VIN', RED.v5, R1], ['3V3', RED.v3, R2], ['GND', RED.gnd, R3]],
    der: [['GPIO21', RED.sda, R1], ['GPIO22', RED.scl, R2], ['GPIO4', RED.aux, R3]],
  });
  const S = bloque({
    x: 430, y: 96, w: 170, h: 170, tono: 'sensor', titulo: t('Sensor I²C', 'I²C sensor'),
    izq: [['SDA', RED.sda, R1], ['SCL', RED.scl, R2]], der: [['VCC', RED.v3, R1], ['GND', RED.gnd, R2]],
  });
  const B = bloque({
    x: 430, y: 286, w: 210, h: 164, tono: 'modulo', titulo: 'BSS138', sub: t('(pull-up a cada lado)', '(pull-up on each side)'),
    izq: [['LV1', RED.aux, R3]], der: [['HV1', RED.aux, R3]],
    abajo: [['LV', RED.v3, 470], ['GND', RED.gnd, 535], ['HV', RED.v5, 600]],
  });
  const D = bloque({
    x: 710, y: 286, w: 126, h: 164, tono: 'sensor', titulo: 'DHT',
    izq: [['DATA', RED.aux, R3]], abajo: [['VCC', RED.v5, 742], ['GND', RED.gnd, 804]],
  });
  let s = E.fondo + S.fondo + B.fondo + D.fondo;

  // Alimentación del devkit
  const XL = E.izq[0].borde - 26;
  s += cable(`M${XL} ${R1}H${E.izq[0].x}`, RED.v5) + '\n';
  s += cable(`M${XL} ${R2}H${E.izq[1].x}`, RED.v3) + '\n';
  s += cable(`M${E.izq[2].x} ${R3}H${XL - 20}v16`, RED.gnd) + '\n' + tierra(XL - 20, R3 + 16) + '\n';

  // I²C: directo, a 3,3 V
  s += cable(`M${E.der[0].x} ${R1}H${S.izq[0].x}`, RED.sda) + '\n';
  s += cable(`M${E.der[1].x} ${R2}H${S.izq[1].x}`, RED.scl) + '\n';
  const XS = S.der[0].borde + 26;
  s += cable(`M${S.der[0].x} ${R1}H${XS}`, RED.v3) + '\n';
  s += cable(`M${S.der[1].x} ${R2}H${XS + 10}v16`, RED.gnd) + '\n' + tierra(XS + 10, R2 + 16) + '\n';

  // DATA del DHT: GPIO4 → LV1 … HV1 → DATA
  s += cable(`M${E.der[2].x} ${R3}H${B.izq[0].x}M${B.der[0].x} ${R3}H${D.izq[0].x}`, RED.aux) + '\n';
  const YB = B.abajo[0].borde, YR = YB + 34;
  for (const p of [...B.abajo, ...D.abajo]) {
    if (p.n === 'GND') s += cable(`M${p.x} ${p.y}V${YB + 26}`, RED.gnd) + '\n' + tierra(p.x, YB + 26) + '\n';
    else s += cable(`M${p.x} ${p.y}V${YR - 11}`, p.col) + '\n';
  }

  s += E.frente + S.frente + B.frente + D.frente;

  // Rótulos de red
  s += rotulo(XL, R1, '+5 V', RED.v5, 46) + '\n';
  s += rotulo(XL, R2, t('3V3 (salida)', '3V3 (output)'), RED.v3) + '\n';
  s += rotulo(XS, R1, '3V3', RED.v3, 40, 'izq') + '\n';
  s += rotulo(B.abajo[0].x, YR, '3V3', RED.v3, 40, 'centro') + '\n';
  s += rotulo(B.abajo[2].x, YR, '+5 V', RED.v5, 46, 'centro') + '\n';
  s += rotulo(D.abajo[0].x, YR, '+5 V', RED.v5, 46, 'centro') + '\n';

  // Qué tensión lleva cada tramo del DATA
  const tramo = (x0, x1, txt, col) => texto((x0 + x1) / 2, R3 - 12, txt, { tam: 14, peso: 700, color: col, ancla: 'middle' });
  s += tramo(E.der[2].borde, B.izq[0].borde, t('3,3 V', '3.3 V'), RED.v3) + '\n';
  s += tramo(B.der[0].borde, D.izq[0].borde, '5 V', RED.v5) + '\n';

  s += leyenda([[RED.v5, '+5 V'], [RED.v3, '3V3'], [RED.gnd, 'GND'], [RED.sda, 'SDA'], [RED.scl, 'SCL'], [RED.aux, 'DATA']],
    { ancho: W, cols: 3, colW: 80, ultima: 54 });
  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('PINOUT de Clima («I²C · todos los sensores a 3V3» y «DHT · 5 V con BSS138»).',
      'Climate sensor PINOUT (“I²C · all sensors at 3V3” and “DHT · 5 V with BSS138”).'),
  });
  return lienzo({ ancho: W, alto: H, titulo: t('5 V y 3,3 V en un Clima', '5 V and 3.3 V on a Climate sensor') }, s);
});
