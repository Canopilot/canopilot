// Lección 16: el relé del canal prende la bobina del contactor y la carga va en sus contactos. Estilo B (esquema).
// Cableado: aprender/16-cargas-grandes-contactor.md, «Cómo se conecta su bobina a un canal».
// node tools/diagramas/16-contactor.mjs
import { C, RED, t, guardar, lienzo, pie, pieAlto, leyenda, texto, nota, bloque, cable, punto, bobina } from './estilo.mjs';
import { interruptor } from './piezas-esquema.mjs';

const TR = C.muted;
// Fusible horizontal centrado en (x, y), con su nombre arriba (dy < 0) o abajo (dy > 0).
function fusible(x, y, col, nombre, dy) {
  return `<rect x="${x - 19}" y="${y - 8}" width="38" height="16" rx="2" fill="${C.surf}" stroke="${col}" stroke-width="2"/>` +
    cable(`M${x - 19} ${y}H${x + 19}`, col, 1.6) + texto(x, y + dy, nombre, { tam: 13, peso: 600, ancla: 'middle' }) + '\n';
}
// Contacto abierto horizontal de x0 a x1 a la altura y: la hoja gira en px y no llega a kx.
function abierto(x0, x1, y, px, kx, col) {
  return cable(`M${x0} ${y}H${px}M${kx} ${y}H${x1}`, col) + cable(`M${px} ${y}L${kx - 2.5} ${y - 14}`, TR, 2.6) +
    `<circle cx="${px}" cy="${y}" r="3.8" fill="${TR}"/><circle cx="${kx}" cy="${y}" r="3.6" fill="${C.surf}" stroke="${TR}" stroke-width="1.8"/>\n`;
}
// Contacto del relé suelto: la hoja gira en el COM y toca NC; NA queda abierto (como en carga-en-rele).
function contactoRele(x0, y, yNC, x1) {
  const px = x0 + 20, kx = x1 - 16;
  let s = cable(`M${x0} ${y}H${px}M${kx} ${y}H${x1}M${kx} ${yNC}H${x1}`, TR, 1.8);
  s += cable(`M${px} ${y}L${kx - 2.5} ${yNC - 3}`, TR, 2.6) + `<circle cx="${px}" cy="${y}" r="3.8" fill="${TR}"/>`;
  for (const k of [y, yNC]) s += `<circle cx="${kx}" cy="${k}" r="3.6" fill="${C.surf}" stroke="${TR}" stroke-width="1.8"/>`;
  return s + '\n';
}

guardar('16-contactor', 'aprender/img/16-contactor', () => {
  const W = 904, TOP = 110, YF = 200, YA1 = 330, YA2 = 390, YN = 470, YT = 510;
  const XR = 270, XK = 530, KW = 220, XB = 172, XA2 = 500;
  const notas = [
    [t('El NA (o el NC: el que habría llevado la carga) va a A1; A2, al neutro del mismo circuito.',
      'NO (or NC: whichever would have carried the load) goes to A1; A2, to the neutral of the same circuit.')],
    [t('Bobina de alterna: sin diodo. En A1-A2, el supresor RC o el varistor del fabricante para esa bobina.',
      "AC coil: no diode. Across A1-A2, the manufacturer's RC suppressor or varistor for that coil.")],
    [t('13-14 es un contacto auxiliar: la carga va en 1/L1 y 2/T1. Neutro y tierra van directo a la carga.',
      '13-14 is an auxiliary contact: the load goes on 1/L1 and 2/T1. Neutral and earth go straight to the load.')],
  ];
  const H = 640 + pieAlto(notas);
  const RED220 = [[t('Neutro', 'Neutral'), RED.neutro, YN], [t('Tierra', 'Earth'), RED.tierra, YT]];

  const S = bloque({
    x: 24, y: TOP, w: 116, h: YT + 30 - TOP, titulo: t('Red 220 V', '220 V mains'), sub: t('(de la térmica)', '(from the breaker)'),
    der: [[t('Fase', 'Live'), RED.fase, YF], ...RED220],
  });
  const R = bloque({
    x: XR, y: 264, w: 190, h: 150, tono: 'modulo', titulo: t('Relé del canal', 'Channel relay'), sub: t('(suelto: NA abierto)', '(off: NO open)'),
    izq: [['COM', RED.fase, YA1]], der: [[t('NA', 'NO'), RED.fase, YA1], ['NC', C.line, YA1 + 44]],
  });
  const K = bloque({
    x: XK, y: TOP, w: KW, h: YA2 + 30 - TOP, titulo: 'Contactor', sub: t('(bobina de 220 V)', '(220 V coil)'),
    izq: [['1/L1', RED.fase, YF], ['A1', RED.fase, YA1], ['A2', RED.neutro, YA2]],
    der: [['2/T1', RED.fase, YF], ['13', C.line, YA1], ['14', C.line, YA2]],
  });
  const L = bloque({
    x: 780, y: TOP, w: 100, h: YT + 30 - TOP, titulo: t('Carga', 'Load'),
    izq: [[t('Fase', 'Live'), RED.fase, YF], ...RED220],
  });
  let s = S.fondo + R.fondo + K.fondo + L.fondo;

  // Carga: fase → fusible de la carga → 1/L1 … 2/T1 → carga; neutro y tierra directo.
  const kIn = XK + 64, kOut = XK + KW - 64;
  s += cable(`M${S.der[0].x} ${YF}H${K.izq[0].x}`, RED.fase) + fusible(310, YF, RED.fase, t('Fusible de la carga', 'Load fuse'), -16);
  s += abierto(kIn, kOut, YF, XK + 80, XK + 128, RED.fase);
  s += cable(`M${K.der[0].x} ${YF}H${L.izq[0].x}`, RED.fase);
  RED220.forEach(([, col, y], i) => { s += cable(`M${S.der[i + 1].x} ${y}H${L.izq[i + 1].x}`, col); });

  // Bobina: la fase, con su fusible chico, al COM; NA → A1; A2 → neutro.
  s += cable(`M${XB} ${YF}V${YA1}H${R.izq[0].x}`, RED.fase) + fusible(214, YA1, RED.fase, t('Fusible chico', 'Small fuse'), 26);
  s += contactoRele(R.izq[0].x + 52, YA1, YA1 + 44, R.der[0].x - 52);
  s += cable(`M${R.der[0].x} ${YA1}H${K.izq[1].x}`, RED.fase);
  s += cable(`M${K.izq[2].x} ${YA2}H${XA2}V${YN}`, RED.neutro);
  // adentro del contactor: bobina, supresor RC y el contacto auxiliar 13-14
  const XC = XK + 96, XRC = XK + 78, XAUX = XK + 134;
  s += cable(`M${K.izq[1].x} ${YA1}H${XC}`, RED.fase) + cable(`M${K.izq[2].x} ${YA2}H${XC}`, RED.neutro);
  s += bobina(XC, YA1 + 9, 3);
  s += `<path d="M${XC + 17} ${YA1 + 5}V${YF - 8}" stroke="${TR}" stroke-width="1.5" stroke-dasharray="4 3"/>\n`;
  s += cable(`M${XRC} ${YA1}V${YA1 + 16}M${XRC} ${YA2 - 16}V${YA2}`, TR, 1.8);
  s += `<rect x="${XRC - 9}" y="${YA1 + 16}" width="18" height="${YA2 - YA1 - 32}" rx="2" fill="${C.surf}" stroke="${TR}" stroke-width="1.6"/>`;
  s += texto(XRC, (YA1 + YA2) / 2 + 4, 'RC', { tam: 10.5, peso: 700, color: TR, ancla: 'middle' }) + '\n';
  s += cable(`M${K.der[1].x} ${YA1}H${XAUX}M${K.der[2].x} ${YA2}H${XAUX}`, TR, 1.8) + interruptor(XAUX, YA1, YA2).svg;
  s += punto(XB, YF, RED.fase) + punto(XA2, YN, RED.neutro) + punto(XRC, YA1, RED.fase) + punto(XRC, YA2, RED.neutro);

  s += S.frente + R.frente + K.frente + L.frente;
  s += nota({ x: 24, y: 562, w: W - 48, h: 56, tipo: 'peligro', lineas: [
    t('220 V: con las térmicas bajas. Si nunca cableaste 220 V, lo hace un electricista matriculado.',
      'With 220 V, the breakers off. If you have never wired 220 V, a licensed electrician does it.'),
    t('Dos fusibles aparte: el chico, el que diga la hoja del contactor; el de la carga, con su cable, para la corriente de la carga.',
      "Two separate fuses: the small one, as the contactor's datasheet says; the load fuse, with its cable, for the load's current.")] }) + '\n';
  s += leyenda([[RED.fase, t('Fase', 'Live')], [RED.neutro, t('Neutro', 'Neutral')], [RED.tierra, t('Tierra', 'Earth')]],
    { ancho: W, cols: 3, colW: 92, ultima: 64 });
  s += pie({ ancho: W, alto: H, notas, fuentes: t('Lección 16 · Cargas grandes: el contactor › Teoría mínima.', 'Lesson 16 · Big loads: the contactor › Core theory.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('El contactor: el relé prende su bobina', 'The contactor: the relay switches its coil'),
    alt: t('La fase pasa por un fusible chico al COM del relé y del NA a A1 del contactor; A2 va al neutro. La carga toma la fase por su fusible, entra por 1/L1 y sale por 2/T1; neutro y tierra van directo',
      'The live goes through a small fuse to the relay COM and from NO to A1 of the contactor; A2 goes to neutral. The load takes the live through its fuse, in at 1/L1 and out at 2/T1; neutral and earth go direct'),
  }, s);
});
