// Piezas del estilo B que todavía no están en estilo.mjs: resistencia (con patas y zigzag de 36 px, o con el zigzag a
// todo lo largo: resistenciaH y resistenciaV), capacitor, NPN, switch, reed y motor, más la alimentación del devkit, la de
// las Waveshare (bornesWS y alimentacionWS) y la de un módulo de relés, que repiten los esquemas de los nodos
// (Nodos/*/diagramas/esquema*) y las lecciones de aprender/.
// No es una figura (no llama a guardar()). Si pasan a estilo.mjs, este archivo se borra.
import { C, RED, MARGEN, r1, cable, punto, tierra, rotulo, texto } from './estilo.mjs';

const TR = C.muted;                                   // trazo de las piezas
const pieza = (d, sw = 2) => cable(d, TR, sw);
const contacto = (x, y) => `<circle cx="${x}" cy="${y}" r="3.5" fill="${C.surf}" stroke="${TR}" stroke-width="1.8"/>`;

// Resistencia de (x1, y1) a (x2, y2), horizontal o vertical: zigzag de 36 px al medio y cada pata del color de su red.
export function resistencia(x1, y1, x2, y2, { col1 = TR, col2 = col1 } = {}) {
  const h = y1 === y2, L = h ? x2 - x1 : y2 - y1, s = Math.sign(L), pata = (Math.abs(L) - 36) / 2;
  const a = h ? [x1 + s * pata, y1] : [x1, y1 + s * pata];
  const b = h ? [x2 - s * pata, y2] : [x2, y2 - s * pata];
  const zz = [[3, -6], [6, 12], [6, -12], [6, 12], [6, -12], [6, 12], [3, -6]];
  const d = `M${a[0]} ${a[1]}` + zz.map(([u, v]) => (h ? `l${s * u} ${v}` : `l${v} ${s * u}`)).join('');
  return cable(`M${x1} ${y1}L${a[0]} ${a[1]}`, col1) + cable(`M${b[0]} ${b[1]}L${x2} ${y2}`, col2) + pieza(d);
}

// Resistencia (zigzag que ocupa todo el largo L, sin patas: el cable va aparte) horizontal desde (x0, y).
export const resistenciaH = (x0, y, L = 56, a = 7) => {
  const p = [0, 1, 3, 5, 7, 9, 11, 12].map((k, i) => `${x0 + (L * k) / 12} ${i === 0 || i === 7 ? y : y + (i % 2 ? -a : a)}`);
  return cable(`M${p.join('L')}`, C.muted, 2.2);
};
// Lo mismo, vertical desde (x, y0).
export const resistenciaV = (x, y0, L, a = 7) => {
  const p = [0, 1, 3, 5, 7, 9, 11, 12].map((k, i) => `${i === 0 || i === 7 ? x : x + (i % 2 ? a : -a)} ${y0 + (L * k) / 12}`);
  return cable(`M${p.join('L')}`, C.muted, 2.2);
};

// Capacitor vertical de y1 a y2, placas al medio. polar: el + junto a la placa de arriba.
export function capacitor(x, y1, y2, { polar = false, col1 = TR, col2 = col1 } = {}) {
  const m = (y1 + y2) / 2, g = 4;
  let s = cable(`M${x} ${y1}V${m - g}`, col1) + cable(`M${x} ${m + g}V${y2}`, col2);
  s += pieza(`M${x - 12} ${m - g}h24M${x - 12} ${m + g}h24`, 2.6);
  if (polar) s += pieza(`M${x + 15} ${m - 12}h7M${x + 18.5} ${m - 15.5}v7`, 1.6);
  return s;
}

// Transistor NPN con la base entrando desde (bx, by). Devuelve { svg, c, e }: puntas de colector (arriba) y emisor (abajo).
export function npn(bx, by) {
  const bar = bx + 22, px = bx + 36;
  let s = `<circle cx="${bx + 30}" cy="${by}" r="19" fill="${C.surf}" stroke="${TR}" stroke-width="1.6"/>`;
  s += pieza(`M${bx} ${by}H${bar}`) + pieza(`M${bar} ${by - 11}V${by + 11}`, 2.8);
  s += pieza(`M${bar} ${by - 5}L${px} ${by - 14}V${by - 30}M${bar} ${by + 5}L${px} ${by + 14}V${by + 30}`);
  const n = Math.hypot(14, 9), ux = 14 / n, uy = 9 / n, tx = px, ty = by + 14, qx = tx - 9 * ux, qy = ty - 9 * uy;
  s += `<path d="M${tx} ${ty}L${r1(qx - 4.5 * uy)} ${r1(qy + 4.5 * ux)}L${r1(qx + 4.5 * uy)} ${r1(qy - 4.5 * ux)}Z" fill="${TR}"/>`;
  return { svg: s, c: [px, by - 30], e: [px, by + 30] };
}

// Interruptor normal abierto, vertical de y1 a y2. Devuelve { svg, a, b }: y de los contactos de arriba y de abajo.
export function interruptor(x, y1, y2, { col1 = TR, col2 = col1 } = {}) {
  const m = (y1 + y2) / 2, a = m - 13, b = m + 13;
  const s = cable(`M${x} ${y1}V${a}`, col1) + cable(`M${x} ${b}V${y2}`, col2) +
    pieza(`M${x} ${b}L${x + 15} ${a - 3}`, 2.2) + contacto(x, a) + contacto(x, b);
  return { svg: s, a, b };
}

// Reed (flotante de contacto) vertical de y1 a y2: ampolla con las dos láminas sin tocarse.
export function reed(x, y1, y2, { col1 = TR, col2 = col1 } = {}) {
  const m = (y1 + y2) / 2, a = m - 22, b = m + 22;
  return cable(`M${x} ${y1}V${a}`, col1) + cable(`M${x} ${b}V${y2}`, col2) +
    `<rect x="${x - 11}" y="${a}" width="22" height="44" rx="11" fill="${C.surf}" stroke="${TR}" stroke-width="1.6"/>` +
    pieza(`M${x} ${a}v5l-4 4V${m + 5}M${x} ${b}v-5l4 -4V${m - 5}`, 2);
}

// Motor (el cooler): círculo con M en (x, y).
export function motor(x, y, r = 15) {
  return `<circle cx="${x}" cy="${y}" r="${r}" fill="${C.surf}" stroke="${TR}" stroke-width="2"/>` +
    texto(x, y + 5, 'M', { tam: 14, peso: 600, color: TR, ancla: 'middle' });
}

// Alimentación del devkit, a la izquierda del bloque E (pines izq 3V3, VIN y GND, de arriba abajo, separados ≥ 30):
// 3V3 y +5 V con su rótulo, el 1000 µF de VIN a GND y la masa. Devuelve { fondo (cables), frente (rótulos y valor) }.
export function alimentacion(E, { xCap = 100, xGnd = 134 } = {}) {
  const p3 = E.pin('3V3'), pv = E.pin('VIN'), pg = E.pin('GND'), yb = pv.y + 66;
  let fondo = cable(`M${MARGEN + 40} ${p3.y}H${p3.x}`, RED.v3) + cable(`M${MARGEN + 44} ${pv.y}H${pv.x}`, RED.v5);
  fondo += capacitor(xCap, pv.y, yb, { polar: true, col1: RED.v5, col2: RED.gnd }) + tierra(xCap, yb);
  fondo += cable(`M${pg.x} ${pg.y}H${xGnd}v14`, RED.gnd) + tierra(xGnd, pg.y + 14);
  const frente = punto(xCap, pv.y, RED.v5) + rotulo(MARGEN, p3.y, '3V3', RED.v3, 40, 'izq') +
    rotulo(MARGEN, pv.y, '+5 V', RED.v5, 44, 'izq') + texto(xCap - 18, (pv.y + yb) / 2 + 5, '1000 µF', { ancla: 'end' });
  return { fondo, frente };
}

// Bornera de alimentación de las Waveshare: los dos pines izq del bloque, a las alturas y1 (+) e y2 (−).
const WS_MAS = '+ 7-36 V', WS_MENOS = '− 7-36 V';
export const bornesWS = (y1, y2) => [[WS_MAS, RED.v5, y1, 76], [WS_MENOS, RED.gnd, y2, 76]];

// Alimentación de las Waveshare, a la izquierda del bloque E (pines de bornesWS): +12/24 V con su rótulo y el − a masa.
export function alimentacionWS(E, { xGnd = 134 } = {}) {
  const pv = E.pin(WS_MAS), pg = E.pin(WS_MENOS);
  const fondo = cable(`M${MARGEN + 76} ${pv.y}H${pv.x}`, RED.v5) + cable(`M${pg.x} ${pg.y}H${xGnd}v14`, RED.gnd) + tierra(xGnd, pg.y + 14);
  return { fondo, frente: rotulo(MARGEN, pv.y, '+12/24 V', RED.v5, 76, 'izq') };
}

// Pin de masa o de 3V3 a la derecha de un bloque: un tramo corto y la masa, o el rótulo de la red.
export function patita(p, txt = 'GND', col = RED.gnd) {
  if (txt === 'GND') return { fondo: cable(`M${p.x} ${p.y}h22v14`, col) + tierra(p.x + 22, p.y + 14), frente: '' };
  const w = Math.round(txt.length * 7.3 + 17);
  return { fondo: cable(`M${p.x} ${p.y}h28`, col), frente: rotulo(p.x + 28, p.y, txt, col, w, 'izq') };
}

// Patas de alimentación de abajo de un módulo: VCC y LV a 3V3, JD-VCC y HV a +5 V, GND a masa.
export function alimentacionModulo(M) {
  let fondo = '', frente = '';
  for (const p of M.abajo) {
    const y = p.borde;
    if (p.n === 'GND') { fondo += cable(`M${p.x} ${p.y}V${y + 16}`, RED.gnd) + tierra(p.x, y + 16); continue; }
    const [txt, col, w] = ['VCC', 'LV'].includes(p.n) ? ['3V3', RED.v3, 40] : ['+5 V', RED.v5, 44];
    fondo += cable(`M${p.x} ${p.y}V${y + 20}`, col);
    frente += rotulo(p.x, y + 31, txt, col, w, 'centro');
  }
  return { fondo, frente };
}
