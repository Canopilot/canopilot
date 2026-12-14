// Riego en las Waveshare: relés en la placa (bomba y zonas) y los dos flotantes del tanque de solución. Estilo B, como
// riego-esquema.mjs. node tools/diagramas/riego-esquema-ws.mjs
// Pines: Nodos/Riego/riego-s3.yaml, riego-s3-6ch.yaml y PINOUT.md («Placas Waveshare»).
import {
  C, RED, t, negrita, guardar, lienzo, pie, pieAlto, leyenda, texto, bloque, cable, punto, rotulo, tierra, terminal,
} from './estilo.mjs';
import { bornesWS, alimentacionWS, patita, resistencia, capacitor, reed } from './piezas-esquema.mjs';

const W = 840, TOP = 84, EX = 160, EW = 220, ER = EX + EW, XT = ER + 32, XF = ER + 270;
const fila = (i) => TOP + 80 + i * 32;
const VIN = bornesWS(fila(0), fila(1));
const carga = (i) => (i ? t(`Zona ${i}`, `Zone ${i}`) : t('Bomba de riego', 'Irrigation pump'));
const opcional = () => [t('Todo es opcional: cableá sólo lo que uses.', 'Everything is optional: wire only what you use.')];
const BAJO = () => [t('Flotante BAJO', 'BAJO float switch'), t('(aviso)', '(alert)')];
const CORTE = () => [t('Flotante CORTE', 'CORTE float switch'), t('(traba el riego)', '(interlock)')];

// Relés de la placa: CH1 la bomba y el resto, las zonas.
function reles(E, n) {
  const der = E.der.slice(0, n);
  return {
    fondo: cable(der.map((p) => `M${p.x} ${p.y}H${XT - 4}`).join(''), RED.carga, 1.8),
    frente: der.map((p, i) => terminal(XT, p.y) + texto(XT + 12, p.y + 4.5, negrita(carga(i)), { clase: 'car' })).join(''),
  };
}

// Tramo de cable al flotante (punteado), con su rótulo, y el nombre del flotante a la derecha.
const tramo = (x0, y) => `<path d="M${x0} ${y}H${XF}" fill="none" stroke="${RED.sig}" stroke-width="2.2" stroke-dasharray="7 5"/>`;
const nombre = (y, [n, rol]) => texto(XF + 22, y + 28, n, { peso: 600 }) + texto(XF + 22, y + 46, rol, { color: C.muted });

guardar('riego-esquema-s3w', 'Nodos/Riego/diagramas/esquema-s3w', () => {
  const Y1 = 500, Y2 = 610, YQ = 700, YB = YQ + 32;
  const notas = [opcional(),
    [t('Flotantes: con agua cierran a DGND. DI1 y DI2 son entradas aisladas: sin resistencias ni capacitor.',
      'Float switches: they close to DGND in water. DI1 and DI2 are isolated inputs: no resistors or capacitor.')]];
  const H = YB + 50 + pieAlto(notas);
  const E = bloque({
    x: EX, y: TOP, w: EW, h: YB - TOP, tono: 'esp', titulo: 'ESP32-S3-ETH-8DI-8RO', sub: '(Waveshare)', izq: VIN,
    der: [...Array.from({ length: 7 }, (_, i) => [`CH${i + 1}`, RED.carga, fila(i)]),
      ['DI1', RED.sig, Y1], ['DI2', RED.sig, Y2], ['DGND', RED.gnd, YQ]],
  });
  const al = alimentacionWS(E), r = reles(E, 7), d = patita(E.pin('DGND'), 'DGND', RED.gnd);
  let s = E.fondo + al.fondo + r.fondo + d.fondo, frente = '';

  // Flotantes: DI → cable → reed → DGND (entrada aislada, sin pull-up).
  for (const [g, y, n] of [['DI1', Y1, BAJO()], ['DI2', Y2, CORTE()]]) {
    s += cable(`M${E.pin(g).x} ${y}H${ER + 40}`, RED.sig) + tramo(ER + 40, y);
    s += reed(XF, y, y + 64, { col1: RED.sig, col2: RED.gnd });
    frente += rotulo(XF, y + 75, 'DGND', RED.gnd, 46, 'centro') + texto((ER + 40 + XF) / 2, y - 8, 'Cable', { clase: 'car' }) + nombre(y, n);
  }

  s += E.frente + al.frente + r.frente + d.frente + frente;
  s += texto(ER - 12, Y1 - 26, t('Entradas', 'Inputs'), { tam: 12.5, color: C.muted, ancla: 'end' });
  s += leyenda([[RED.v5, '+12/24 V'], [RED.gnd, 'GND'], [RED.sig, t('Señal', 'Signal')], [RED.carga, t('Carga', 'Load')]],
    { ancho: W, cols: 4, colW: 92, ultima: 66 });
  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('PINOUT de Riego › Placas Waveshare; riego-s3.yaml. Los 220 V de las cargas no se dibujan.',
      "Irrigation node PINOUT › Waveshare boards; riego-s3.yaml. The loads' 220 V is not drawn."),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('Riego: placa 8DI-8RO', 'Irrigation node: 8DI-8RO board'),
    alt: t('Esquema del Riego en la Waveshare ESP32-S3-ETH-8DI-8RO: fuente de 12 o 24 V a la bornera; la bomba en CH1 y las zonas 1-6 en CH2-CH7; flotante BAJO entre DI1 y DGND y CORTE entre DI2 y DGND',
      'Irrigation node schematic on the Waveshare ESP32-S3-ETH-8DI-8RO: 12 or 24 V supply to the terminal block; the pump on CH1 and zones 1-6 on CH2-CH7; BAJO float switch between DI1 and DGND and CORTE between DI2 and DGND'),
  }, s);
});

guardar('riego-esquema-s3w6', 'Nodos/Riego/diagramas/esquema-s3w6', () => {
  const Y1 = 500, Y2 = 610, Y3 = 690, YG = 722, YB = YG + 32, XN = ER + 40, XC = ER + 90, XR = ER + 110;
  const notas = [opcional(),
    [t('Flotantes: con agua cierran a GND. Pull-up interno + 10 kΩ a 3V3, 1 kΩ en serie al cable y 100 nF a GND.',
      'Float switches: they close to GND in water. Internal pull-up + 10 kΩ to 3V3, 1 kΩ in series with the cable and 100 nF to GND.')]];
  const H = YB + 50 + pieAlto(notas);
  const E = bloque({
    x: EX, y: TOP, w: EW, h: YB - TOP, tono: 'esp', titulo: 'ESP32-S3-Relay-6CH', sub: '(Waveshare)', izq: VIN,
    der: [...Array.from({ length: 6 }, (_, i) => [`CH${i + 1}`, RED.carga, fila(i)]),
      ['IO4', RED.sig, Y1], ['IO5', RED.sig, Y2], ['3V3', RED.v3, Y3], ['GND', RED.gnd, YG]],
  });
  const al = alimentacionWS(E), r = reles(E, 6), v = patita(E.pin('3V3'), '3V3', RED.v3), g = patita(E.pin('GND'));
  let s = E.fondo + al.fondo + r.fondo + v.fondo + g.fondo, frente = '';

  // Flotantes, como en el devkit: 10 kΩ a 3V3, 100 nF a masa, 1 kΩ en serie, el cable y el reed a masa.
  for (const [g2, y, n] of [['IO4', Y1, BAJO()], ['IO5', Y2, CORTE()]]) {
    s += cable(`M${E.pin(g2).x} ${y}H${XR}`, RED.sig) + resistencia(XR, y, XR + 64, y, { col1: RED.sig }) + tramo(XR + 64, y);
    s += resistencia(XN, y, XN, y - 56, { col1: RED.sig, col2: RED.v3 });
    s += capacitor(XC, y, y + 56, { col1: RED.sig, col2: RED.gnd }) + tierra(XC, y + 56);
    s += reed(XF, y, y + 64, { col1: RED.sig, col2: RED.gnd }) + tierra(XF, y + 64);
    frente += punto(XN, y, RED.sig) + punto(XC, y, RED.sig) + rotulo(XN, y - 67, '3V3', RED.v3, 40, 'centro');
    frente += texto(XN + 14, y - 24, '10 kΩ') + texto(XC + 20, y + 33, '100 nF') + texto(XR + 32, y - 14, '1 kΩ', { ancla: 'middle' });
    frente += texto((XR + 64 + XF) / 2, y - 8, 'Cable', { clase: 'car' }) + nombre(y, n);
  }

  s += E.frente + al.frente + r.frente + v.frente + g.frente + frente;
  s += texto(ER - 12, Y1 - 26, t('Conector H1', 'H1 header'), { tam: 12.5, color: C.muted, ancla: 'end' });
  s += leyenda([[RED.v5, '+12/24 V'], [RED.v3, '3V3'], [RED.gnd, 'GND'], [RED.sig, t('Señal', 'Signal')], [RED.carga, t('Carga', 'Load')]],
    { ancho: W, cols: 3, colW: 100, ultima: 66 });
  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('PINOUT de Riego › Placas Waveshare; riego-s3-6ch.yaml. Los 220 V de las cargas no se dibujan.',
      "Irrigation node PINOUT › Waveshare boards; riego-s3-6ch.yaml. The loads' 220 V is not drawn."),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('Riego: placa Relay-6CH', 'Irrigation node: Relay-6CH board'),
    alt: t('Esquema del Riego en la Waveshare ESP32-S3-Relay-6CH: fuente de 12 o 24 V a la bornera; la bomba en CH1 y las zonas 1-5 en CH2-CH6; flotantes BAJO en IO4 y CORTE en IO5 del conector H1, con 10 kΩ a 3V3, 100 nF a GND y 1 kΩ en serie',
      'Irrigation node schematic on the Waveshare ESP32-S3-Relay-6CH: 12 or 24 V supply to the terminal block; the pump on CH1 and zones 1-5 on CH2-CH6; BAJO float switch on IO4 and CORTE on IO5 of the H1 header, with 10 kΩ to 3V3, 100 nF to GND and 1 kΩ in series'),
  }, s);
});
