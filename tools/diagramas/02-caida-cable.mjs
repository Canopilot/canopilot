// La caída en el cable: la fuente central da 5,1-5,2 V y a VIN llega menos, por el hilo de +5 V y el de GND.
// Estilo B (esquema). node tools/diagramas/02-caida-cable.mjs
import { C, RED, t, guardar, lienzo, pie, pieAlto, leyenda, texto, bloque, cable, punto } from './estilo.mjs';
import { resistenciaH } from './piezas-esquema.mjs';

// Capacitor con + en vertical: placas en cy ± 5. No está en estilo.mjs.
const capacitor = (cx, cy, w = 30) =>
  cable(`M${cx - w / 2} ${cy - 5}h${w}M${cx - w / 2} ${cy + 5}h${w}`, C.muted, 2.6) + '\n' +
  cable(`M${cx - w / 2 - 11} ${cy - 13}h9M${cx - w / 2 - 6.5} ${cy - 17.5}v9`, C.muted, 1.8);
// Flecha de tensión entre dos alturas, con punta en los dos extremos.
const flechaDoble = (x, y0, y1, col) =>
  cable(`M${x} ${y0 + 6}V${y1 - 6}`, col, 1.6) + '\n' +
  `<path d="M${x - 5} ${y0 + 9}L${x} ${y0}L${x + 5} ${y0 + 9}ZM${x - 5} ${y1 - 9}L${x} ${y1}L${x + 5} ${y1 - 9}Z" fill="${col}"/>`;
// Punta de flecha sobre un cable horizontal: dir +1 a la derecha, -1 a la izquierda.
const sentido = (x, y, dir, col) => `<path d="M${x - 6 * dir} ${y - 6}L${x + 5 * dir} ${y}L${x - 6 * dir} ${y + 6}Z" fill="${col}"/>`;

guardar('02-caida-cable', 'aprender/img/02-caida-cable', () => {
  const W = 860;
  const Y1 = 182, Y2 = 316;                     // filas: +5 V y GND
  const RX = 300, RL = 60;                      // las dos resistencias del cable
  const CX = 540;                               // capacitor
  const notas = [
    [t('La corriente va por el hilo de +5 V y vuelve por el de GND: cae tensión en los dos. Más largo, más fino',
      'The current goes out on the +5 V wire and comes back on the GND wire: voltage drops in both. Longer, thinner'),
    t('o más corriente (los picos de WiFi): más caída. El regulador del devkit necesita ~4,3 V en VIN.',
      'or more current (the WiFi peaks): more drop. The devkit regulator needs ~4.3 V at VIN.')],
  ];
  const H = 380 + pieAlto(notas);

  const F = bloque({
    x: 24, y: 104, w: 190, h: 244, tono: 'neutro', titulo: t('Fuente central', 'Central supply'),
    der: [['+5 V', RED.v5, Y1], ['GND', RED.gnd, Y2]],
  });
  const N = bloque({
    x: 670, y: 104, w: 166, h: 244, tono: 'esp', titulo: t('Nodo', 'Node'), sub: '(devkit)',
    izq: [['VIN', RED.v5, Y1], ['GND', RED.gnd, Y2]],
  });
  const [VIN, NG] = N.izq;
  let s = F.fondo + N.fondo;

  // El cable: dos hilos, cada uno con su resistencia
  s += cable(`M${F.der[0].x} ${Y1}H${RX}M${RX + RL} ${Y1}H${VIN.x}`, RED.v5) + '\n' + resistenciaH(RX, Y1, RL) + '\n';
  s += cable(`M${F.der[1].x} ${Y2}H${RX}M${RX + RL} ${Y2}H${NG.x}`, RED.gnd) + '\n' + resistenciaH(RX, Y2, RL) + '\n';
  s += texto(RX + RL / 2, Y1 - 18, t('Hilo de +5 V', '+5 V wire'), { tam: 14, peso: 600, color: RED.v5, ancla: 'middle' }) + '\n';
  s += texto(RX + RL / 2, Y2 + 30, t('Hilo de GND', 'GND wire'), { tam: 14, peso: 600, color: RED.gnd, ancla: 'middle' }) + '\n';

  // Sentido de la corriente
  const AX = 440;
  s += sentido(AX, Y1, 1, RED.v5) + '\n' + sentido(AX, Y2, -1, RED.gnd) + '\n';
  s += texto(AX, Y1 - 14, t('Va', 'Out'), { clase: 'car' }).replace('<text', '<text text-anchor="middle"') + '\n';
  s += texto(AX, Y2 + 26, t('Vuelve', 'Back'), { clase: 'car' }).replace('<text', '<text text-anchor="middle"') + '\n';

  // Capacitor de 1000 µF en la entrada del nodo
  const CY = (Y1 + Y2) / 2;
  s += cable(`M${CX} ${Y1}V${CY - 5}`, RED.v5) + '\n' + cable(`M${CX} ${Y2}V${CY + 5}`, RED.gnd) + '\n';
  s += capacitor(CX, CY) + '\n';
  s += punto(CX, Y1, RED.v5, 4) + '\n' + punto(CX, Y2, RED.gnd, 4) + '\n';
  s += texto(CX + 24, CY - 2, '1000 µF', { tam: 14, peso: 600 }) + '\n';
  s += texto(CX + 24, CY + 16, t('Cubre los picos', 'Covers the peaks'), { clase: 'car' }) + '\n';

  s += F.frente + N.frente;

  // Tensión a cada lado: lo que da la fuente y lo que llega a VIN
  const fx = F.der[0].x - 26, nx = VIN.x + 26;
  s += flechaDoble(fx, Y1 + 18, Y2 - 18, C.ink) + '\n';
  s += texto(fx - 12, CY + 5, t('5,1-5,2 V', '5.1-5.2 V'), { tam: 15, peso: 700, ancla: 'end' }) + '\n';
  s += flechaDoble(nx, Y1 + 18, Y2 - 18, C.ink) + '\n';
  s += texto(nx + 12, CY - 4, t('4,8 V', '4.8 V'), { tam: 15, peso: 700 }) + '\n';
  s += texto(nx + 12, CY + 15, t('o más', 'or more'), { clase: 'car' }) + '\n';

  s += leyenda([[RED.v5, '+5 V'], [RED.gnd, 'GND']], { ancho: W, colW: 84, ultima: 44 });
  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('HARDWARE §3, PINOUT de Clima («Consumo») y Armar el tablero (4,8 V con la fuente en 5,1-5,2 V).',
      'HARDWARE §3, Climate sensor PINOUT (“Power draw”) and Building the control panel (4.8 V with the supply at 5.1-5.2 V).'),
  });
  return lienzo({ ancho: W, alto: H, titulo: t('Caída en el cable: al nodo llega menos', 'Voltage drop in the cable: less reaches the node') }, s);
});
