// Clima: sensores I²C, DHT por el BSS138, divisor del riel de 5 V y cooler. Estilo B. node tools/diagramas/clima-esquema.mjs
// Pines: Nodos/Clima/clima.yaml (substitutions) y PINOUT.md. La lección aprender/01 pregunta sobre este dibujo: SDA de
// los tres sensores con un punto en cada unión, el SCL del SHT31 cruza el SDA sin punto, 3V3 al VCC de los de arriba,
// +5 V al de los DHT de la derecha y GPIO35 con un 10 kΩ a +5 V y otro a GND.
import {
  RED, t, guardar, lienzo, pie, pieAlto, leyenda, texto, bloque, cable, punto, rotulo, tierra,
} from './estilo.mjs';
import { alimentacion, alimentacionModulo, resistencia, motor } from './piezas-esquema.mjs';

guardar('clima-esquema', 'Nodos/Clima/diagramas/esquema', () => {
  const W = 900, SY = 88, SW = 174, YSDA = 268, YSCL = 300, YR = 600;
  const fila = (y0, i) => y0 + 80 + i * 32;
  const notas = [
    [t('I²C a 3V3, con pull-ups a 3V3: los traen los módulos; si ninguno, 4,7 kΩ por línea. Una dirección por sensor.',
      'I²C at 3V3, with pull-ups to 3V3: the modules bring them; if none does, 4.7 kΩ per line. One address per sensor.')],
    [t('DHT opcionales, con DATA por el BSS138. Divisor 10 kΩ / 10 kΩ 1 %: 2,5 V en GPIO35 con el riel en 5 V.',
      'Optional DHTs, with DATA through the BSS138. 10 kΩ / 10 kΩ 1 % divider: 2.5 V on GPIO35 with the rail at 5 V.')],
  ];
  const H = 742 + pieAlto(notas);

  const E = bloque({
    x: 160, y: 190, w: 150, h: YR + 42 - 190, tono: 'esp', titulo: 'ESP32 WROOM-32', sub: '(devkit)',
    izq: [['3V3', RED.v3, YSDA], ['VIN', RED.v5, YSCL], ['GND', RED.gnd, YSCL + 32]],
    der: [['GPIO21', RED.sda, YSDA], ['GPIO22', RED.scl, YSCL], ['GPIO4', RED.aux, fila(314, 0)],
      ['GPIO16', RED.aux, fila(314, 1)], ['GPIO17', RED.aux, fila(314, 2)], ['GPIO35', RED.aux, YR]],
  });
  const S = [['SHT31', 'ADDR→GND: 0x44'], ['SHT30', 'ADDR→3V3: 0x45'], ['BH1750', 'ADDR→GND: 0x23']].map(([n, sub], i) => {
    const x = 330 + i * (SW + 12);
    return bloque({
      x, y: SY, w: SW, h: 110, tono: 'sensor', titulo: n, sub,
      abajo: [['VCC', RED.v3, x + 27, 36], ['GND', RED.gnd, x + 67, 36], ['SDA', RED.sda, x + 107, 36], ['SCL', RED.scl, x + 147, 36]],
    });
  });
  const B = bloque({
    x: 400, y: 314, w: 170, h: fila(314, 2) + 62 - 314, tono: 'modulo', titulo: 'BSS138', sub: t('(4 canales)', '(4 channels)'),
    izq: [1, 2, 3].map((i) => [`LV${i}`, RED.aux, fila(314, i - 1)]),
    der: [1, 2, 3].map((i) => [`HV${i}`, RED.aux, fila(314, i - 1)]),
    abajo: [['LV', RED.v3, 437, 46], ['GND', RED.gnd, 485, 46], ['HV', RED.v5, 533, 46]],
  });
  const D = [0, 1, 2].map((i) => {
    const y = 316 + i * 136;
    return bloque({
      x: 650, y, w: 150, h: 122, tono: 'sensor', titulo: `DHT ${i + 1}`,
      izq: [['DATA', RED.aux, y + 88]], der: [['VCC', RED.v5, y + 74, 46], ['GND', RED.gnd, y + 102, 46]],
    });
  });
  const al = alimentacion(E), ab = alimentacionModulo(B);
  let s = E.fondo + S.map((b) => b.fondo).join('') + B.fondo + D.map((b) => b.fondo).join('') + al.fondo + ab.fondo;

  // I²C: dos líneas horizontales con los sensores colgando; cada SCL cruza la línea del SDA sin tocarla.
  const ult = S[2];
  s += cable(`M${E.pin('GPIO21').x} ${YSDA}H${ult.pin('SDA').x}`, RED.sda) + cable(`M${E.pin('GPIO22').x} ${YSCL}H${ult.pin('SCL').x}`, RED.scl);
  let uniones = '';
  for (const b of S) {
    const [v, g, d, c] = b.abajo;
    s += cable(`M${v.x} ${v.y}V${v.borde + 20}`, RED.v3) + cable(`M${g.x} ${g.y}V${g.borde + 14}`, RED.gnd) + tierra(g.x, g.borde + 14);
    s += cable(`M${d.x} ${d.y}V${YSDA}`, RED.sda) + cable(`M${c.x} ${c.y}V${YSCL}`, RED.scl);
    uniones += rotulo(v.x, v.borde + 31, '3V3', RED.v3, 40, 'centro');
    if (b !== ult) uniones += punto(d.x, YSDA, RED.sda) + punto(c.x, YSCL, RED.scl);
  }

  // DHT: GPIO → LV, HV → DATA de cada DHT (en Z, sin cruces); VCC a +5 V y GND a masa.
  ['GPIO4', 'GPIO16', 'GPIO17'].forEach((g, i) => {
    const p = E.pin(g), lv = B.izq[i], hv = B.der[i], d = D[i].izq[0], xz = 624 - 16 * i;
    s += cable(`M${p.x} ${p.y}H${lv.x}`, RED.aux) + cable(`M${hv.x} ${hv.y}H${xz}V${d.y}H${d.x}`, RED.aux);
    const [vcc, gnd] = D[i].der;
    s += cable(`M${vcc.x} ${vcc.y}H820`, RED.v5) + cable(`M${gnd.x} ${gnd.y}H822v12`, RED.gnd) + tierra(822, gnd.y + 12);
    uniones += rotulo(820, vcc.y, '+5 V', RED.v5, 44, 'izq');
  });

  // Riel de 5 V: divisor 10 kΩ / 10 kΩ en GPIO35.
  const XN = 350;
  s += cable(`M${E.pin('GPIO35').x} ${YR}H${XN}`, RED.aux) + resistencia(XN, YR, 426, YR, { col1: RED.aux, col2: RED.v5 }) + cable(`M426 ${YR}H440`, RED.v5);
  s += resistencia(XN, YR, XN, YR + 64, { col1: RED.aux, col2: RED.gnd }) + tierra(XN, YR + 64);
  uniones += punto(XN, YR, RED.aux) + rotulo(440, YR, '+5 V', RED.v5, 44, 'izq');
  s += texto(388, YR - 14, '10 kΩ', { ancla: 'middle' }) + texto(XN + 14, YR + 37, '10 kΩ');

  // Cooler, colgado de los +5 V.
  const XM = 60, YM = 520;
  s += cable(`M${XM} 481V${YM - 15}`, RED.v5) + motor(XM, YM) + cable(`M${XM} ${YM + 15}V${YM + 42}`, RED.gnd) + tierra(XM, YM + 42);
  uniones += rotulo(XM, 470, '+5 V', RED.v5, 44, 'centro');
  s += texto(XM + 26, YM - 3, t('Cooler 5 V', '5 V fan'), { peso: 600 }) + texto(XM + 26, YM + 15, '30×30', { clase: 'car' });

  s += E.frente + S.map((b) => b.frente).join('') + B.frente + D.map((b) => b.frente).join('') + al.frente + ab.frente + uniones;
  s += leyenda([[RED.v5, '+5 V'], [RED.v3, '3V3'], [RED.gnd, 'GND'], [RED.sda, 'SDA'], [RED.scl, 'SCL'], [RED.aux, t('Señal', 'Signal')]],
    { ancho: W, cols: 3, colW: 80, ultima: 66 });
  s += pie({ ancho: W, alto: H, notas, fuentes: t('PINOUT de Clima y clima.yaml.', 'Climate sensor PINOUT and clima.yaml.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('Clima: sensores, riel de 5 V y cooler', 'Climate sensor: sensors, 5 V rail and fan'),
    alt: t('Esquema del Clima: SHT31, SHT30 y BH1750 por I²C a 3V3 en GPIO21 y 22, tres DHT por el BSS138 en GPIO4, 16 y 17, divisor del riel en GPIO35 y cooler a 5 V',
      'Climate sensor schematic: SHT31, SHT30 and BH1750 over I²C at 3V3 on GPIO21 and 22, three DHTs through the BSS138 on GPIO4, 16 and 17, rail divider on GPIO35 and a 5 V fan'),
  }, s);
});
