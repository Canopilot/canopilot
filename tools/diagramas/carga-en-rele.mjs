// Una carga en un relé del nodo: 220 V y continua, con el fusible antes del COM. Estilo B (esquema).
// node tools/diagramas/carga-en-rele.mjs
import { C, RED, t, negrita, guardar, lienzo, pie, leyenda, texto, nota, bloque, cable } from './estilo.mjs';

// + y − de la carga de continua (12 o 24 V): los colores de + y GND del resto de los esquemas.
const MAS = RED.v5, MENOS = RED.gnd;

// Fusible: rectángulo con el cable pasando por adentro, y su nombre arriba.
function fusible(x, y, col) {
  return `<rect x="${x - 19}" y="${y - 8}" width="38" height="16" rx="2" fill="${C.surf}" stroke="${col}" stroke-width="2"/>` +
    cable(`M${x - 19} ${y}H${x + 19}`, col, 1.6) + '\n' +
    texto(x, y - 16, t('Fusible', 'Fuse'), { tam: 13, peso: 600, ancla: 'middle' });
}

// Contacto del relé suelto: la hoja gira en el COM y toca NC; NA queda abierto.
function contacto(x0, y, yNC, x1) {
  const px = x0 + 20, kx = x1 - 16;
  let s = cable(`M${x0} ${y}H${px}M${kx} ${y}H${x1}M${kx} ${yNC}H${x1}`, C.muted, 1.8);
  s += cable(`M${px} ${y}L${kx - 2.5} ${yNC - 3}`, C.muted, 2.6) + `<circle cx="${px}" cy="${y}" r="3.8" fill="${C.muted}"/>`;
  for (const k of [y, yNC]) s += `<circle cx="${kx}" cy="${k}" r="3.6" fill="${C.surf}" stroke="${C.muted}" stroke-width="1.8"/>`;
  return s + '\n';
}

// Diodo vertical con el cátodo (la barra) arriba.
function diodo(x, yA, yK) {
  const m = (yA + yK) / 2;
  return cable(`M${x} ${yK}V${m - 11}M${x} ${m + 11}V${yA}`, C.ink, 2) +
    `<path d="M${x} ${m - 10}L${x - 11} ${m + 10}H${x + 11}Z" fill="${C.ink}"/>` +
    cable(`M${x - 12} ${m - 11}H${x + 12}`, C.ink, 3) + '\n';
}

guardar('carga-en-rele', 'guias/img/carga-en-rele', () => {
  const W = 900, H = 846;
  const SX = 24, SW = 150, RX = 262, RW = 200, KX = 600, KW = 276, FX = 218;
  let s = '';

  // Un renglón: fuente → fusible → COM; NA → carga; los otros cables directo a la carga.
  function renglon({ y0, titulo, fuente, carga, vivo, directos }) {
    const Y1 = y0 + 86, hS = directos.at(-1)[2] + 28 - y0;
    s += texto(SX, y0 - 16, titulo, { tam: 15, peso: 700 }) + '\n';
    const S = bloque({ x: SX, y: y0, w: SW, h: hS, titulo: fuente[0], sub: fuente[1], der: [[vivo[0], vivo[1], Y1], ...directos] });
    const R = bloque({
      x: RX, y: y0, w: RW, h: 160, tono: 'modulo', titulo: t('Relé del nodo', 'Node relay'), sub: t('(suelto: NA abierto)', '(off: NO open)'),
      izq: [['COM', vivo[1], Y1]], der: [[t('NA', 'NO'), vivo[1], Y1], ['NC', C.line, Y1 + 44]],
    });
    const K = bloque({ x: KX, y: y0, w: KW, h: hS, titulo: carga[0], sub: carga[1], izq: [[vivo[0], vivo[1], Y1], ...directos] });
    s += S.fondo + R.fondo + K.fondo;
    s += contacto(R.izq[0].x + 52, Y1, Y1 + 44, R.der[0].x - 52);
    s += cable(`M${S.der[0].x} ${Y1}H${R.izq[0].x}`, vivo[1], 2.4) + '\n';
    s += cable(`M${R.der[0].x} ${Y1}H${K.izq[0].x}`, vivo[1], 2.4) + '\n';
    directos.forEach(([, col, y], i) => { s += cable(`M${S.der[i + 1].x} ${y}H${K.izq[i + 1].x}`, col, 2.4) + '\n'; });
    s += fusible(FX, Y1, vivo[1]) + '\n';
    return { Y1, K, frente: S.frente + R.frente + K.frente };
  }

  // ===== 220 V =====
  const A = renglon({
    y0: 104, titulo: t('Carga de 220 V', '220 V load'),
    fuente: [t('Red 220 V', '220 V mains')], carga: [t('Carga 220 V', '220 V load'), t('Bomba o válvula', 'Pump or valve')],
    vivo: [t('Fase', 'Live'), RED.fase], directos: [[t('Neutro', 'Neutral'), RED.neutro, 290, 64], [t('Tierra', 'Earth'), RED.tierra, 326, 64]],
  });
  // De dónde viene la red: entre los pines de fase y neutro de la fuente
  [t('Desde la térmica', "From the room's"), t('y el diferencial', 'breaker and RCD'), t('de la sala', '')].forEach((l, i) => {
    if (l) s += texto(SX + SW / 2, A.Y1 + 36 + 19 * i, l, { tam: 13, ancla: 'middle', color: C.muted }) + '\n';
  });
  s += A.frente;
  s += `<path d="M${SX} 382H${W - SX}" stroke="${C.claro}"/>\n`;

  // ===== continua =====
  const yB = 430, YM = yB + 214;
  const B = renglon({
    y0: yB, titulo: t('Carga de continua', 'DC load'),
    fuente: [t('Fuente propia', 'Own supply'), t('(no la de 5 V del nodo)', "(not the node's 5 V)")],
    carga: [t('Carga de 12 o 24 V', '12 or 24 V DC load'), t('de continua (DC o ⎓)', '(marked DC or ⎓)')],
    vivo: ['+', MAS], directos: [['−', MENOS, YM]],
  });
  s += B.frente;
  // Diodo en los bornes de la carga, con la banda (cátodo) del lado del +
  const borde = B.K.izq[0].cx + B.K.izq[0].pw / 2, XD = borde + 26;
  s += cable(`M${borde} ${B.Y1}H${XD}`, MAS, 2.4) + cable(`M${borde} ${YM}H${XD}`, MENOS, 2.4) + '\n';
  s += diodo(XD, YM, B.Y1);
  s += texto(XD - 16, (B.Y1 + YM) / 2 + 5, t('Diodo', 'Diode'), { tam: 13, peso: 600, ancla: 'end' }) + '\n';
  // Cómo se ve el diodo de verdad y cuál va
  const bx = XD + 18, by = B.Y1 + 6, bw = KX + KW - 10 - bx;
  s += `<rect x="${bx}" y="${by}" width="${bw}" height="118" rx="8" fill="${C.bg}"/>\n`;
  s += cable(`M${bx + 16} ${by + 6}V${by + 46}`, C.gris, 1.6);
  s += `<rect x="${bx + 10}" y="${by + 12}" width="12" height="28" rx="3" fill="${C.ink}"/><rect x="${bx + 10}" y="${by + 14}" width="12" height="5" fill="${C.claro}"/>\n`;
  s += texto(bx + 32, by + 22, negrita(t('Banda = cátodo', 'Band = cathode')), { tam: 13 }) + '\n';
  s += texto(bx + 32, by + 41, t('del lado del +', 'on the + side'), { tam: 13 }) + '\n';
  [t('1N4007 en válvulas;', '1N4007 on valves;'), t('en una bomba, uno', 'on a pump, a 3 A one'), t('de 3 A (1N5408)', '(1N5408)')].forEach((l, i) => {
    s += texto(bx + 12, by + 68 + 19 * i, l, { tam: 13 }) + '\n';
  });

  s += nota({ x: SX, y: YM + 44, w: 520, h: 38, lineas: [
    `${negrita(t('Si dice VAC o ~, es alterna:', 'If it says VAC or ~, it is AC:'))} ${t('sin diodo, con su transformador.', 'no diode, with its transformer.')}`] }) + '\n';
  s += nota({ x: SX, y: YM + 94, w: W - 2 * SX, h: 56, tipo: 'peligro', lineas: [
    t('220 V: con las térmicas bajas. Si nunca cableaste 220 V, lo hace un electricista matriculado.',
      'With 220 V, the breakers off. If you have never wired 220 V, a licensed electrician does it.'),
    t('Antes de energizar: caja cerrada, prensacables y continuidad de tierra.', 'Before energizing: box closed, cable glands and earth continuity.')] }) + '\n';

  s += leyenda([[RED.fase, t('Fase', 'Live')], [RED.neutro, t('Neutro', 'Neutral')], [RED.tierra, t('Tierra', 'Earth')], [MAS, '+12/24 V'], [MENOS, 'GND']],
    { ancho: W, cols: 3, colW: 96, ultima: 56 });
  s += pie({ ancho: W, alto: H, fuentes: t('Armar el Riego › Etapa 4; HARDWARE §3; Lección 07 · Relés.', 'Assembling the Irrigation node › Stage 4; HARDWARE §3; Lesson 07 · Relays.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('Una carga en el relé: el fusible antes del COM', 'A load on the relay: the fuse before COM'),
    alt: t('La fase (o el +) pasa por el fusible al COM y del NA a la carga; neutro, tierra y − van directo; en continua, un diodo en los bornes de la carga con la banda del lado del +; en alterna, sin diodo',
      'The live (or the +) goes through the fuse to COM and from NO to the load; neutral, earth and − go direct; on DC, a diode on the load terminals with its band on the + side; on AC, no diode'),
  }, s);
});
