// Soldar en la perfboard: cómo se apoyan la punta y el estaño, y cómo queda una buena, una fría y un puente. Estilo C.
// node tools/diagramas/05-soldadura.mjs
import { C, t, guardar, lienzo, pie, pieAlto, texto, panel, sombra, r1, llamadaTinta } from './estilo.mjs';

// ---------- primitivas propias (estilo.mjs no tiene soldador, placa en corte ni estaño)
const ESTANO = 'url(#l5-estano)';
const DEFS = `<defs><linearGradient id="l5-estano" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="${C.surf}"/><stop offset="0.55" stop-color="${C.claro}"/><stop offset="1" stop-color="${C.borde}"/></linearGradient></defs>`;
const numero = (x, y, n) => `<circle cx="${x}" cy="${y}" r="10" fill="${C.acc}"/><text x="${x}" y="${y + 4.5}" text-anchor="middle" font-size="13" font-weight="700" fill="#fff">${n}</text>`;
// Placa perforada en corte: tablero, pads de cobre arriba y agujeros. k = escala.
function placa(x0, x1, y, pads, k = 1) {
  const g = 16 * k, pw = 44 * k, ph = 5 * k, hw = 8 * k;
  let s = `<rect x="${x0}" y="${y}" width="${x1 - x0}" height="${g}" fill="${C.warnSoft}" stroke="${C.warn}" stroke-opacity="0.6"/>`;
  for (const px of pads) {
    s += `<rect x="${px - hw / 2}" y="${y}" width="${hw}" height="${g}" fill="${C.surf2}"/>`;
    s += `<rect x="${px - pw / 2}" y="${y - ph}" width="${(pw - hw) / 2}" height="${ph}" fill="${C.naranja}"/><rect x="${px + hw / 2}" y="${y - ph}" width="${(pw - hw) / 2}" height="${ph}" fill="${C.naranja}"/>`;
  }
  return s;
}
const pata = (x, y0, y1, w = 5) => `<rect x="${x - w / 2}" y="${y0}" width="${w}" height="${y1 - y0}" fill="${C.borde}" stroke="${C.gris}" stroke-width="0.8"/>`;
// Soldadura buena: filete cóncavo del borde del pad a la pata.
function filete(x, y, mitad, alto, w) {
  const d = `M${x - mitad} ${y} Q${x - w * 1.6} ${y - 2} ${x - w / 2} ${y - alto} L${x + w / 2} ${y - alto} Q${x + w * 1.6} ${y - 2} ${x + mitad} ${y} Z`;
  return `<path d="${d}" fill="${ESTANO}" stroke="${C.gris}" stroke-width="1"/>` +
    `<path d="M${x - mitad * 0.7} ${y - 2} Q${x - w * 1.3} ${y - 4} ${x - w / 2 - 1.5} ${y - alto * 0.8}" fill="none" stroke="#fff" stroke-width="1.6" stroke-linecap="round"/>`;
}
const badge = (x, y, ok) => ok
  ? `<circle cx="${x}" cy="${y}" r="13" fill="${C.verde}"/><path d="M${x - 6} ${y} l4 4.5 l8 -9" fill="none" stroke="#fff" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"/>`
  : `<circle cx="${x}" cy="${y}" r="13" fill="${C.danger}"/><path d="M${x - 5} ${y - 5} l10 10 M${x + 5} ${y - 5} l-10 10" stroke="#fff" stroke-width="2.6" stroke-linecap="round"/>`;

guardar('05-soldadura', 'aprender/img/05-soldadura', () => {
  const W = 900, H = 646 + pieAlto();
  let s = DEFS;

  // ===== arriba: cómo se apoyan la punta y el estaño =====
  s += panel({ x: 16, y: 58, w: 868, h: 320, clave: t('CÓMO:', 'HOW:'), titulo: t('La punta calienta la unión y el estaño va a la unión', 'The tip heats the joint and the solder goes to the joint') });
  const by = 272, jx = 440, k = 1.8, p0 = jx - 115;
  s += placa(152, 728, by, [210, p0, jx, jx + 115, 670], k);
  // resistencia abajo de la placa, con sus patas por p0 y jx
  const yr = by + 29;
  s += `<path d="M${p0} ${yr} V${yr + 24} H${p0 + 28} M${jx} ${yr} V${yr + 24} H${jx - 28}" fill="none" stroke="${C.borde}" stroke-width="5"/>`;
  s += pata(p0, by - 34, yr, 8) + pata(jx, by - 70, yr, 8);
  s += sombra(`<rect x="${p0 + 26}" y="${yr + 11}" width="64" height="26" rx="12" fill="${C.dia}" stroke="${C.warn}" stroke-width="0.8"/>`);
  for (const [dx, c] of [[38, C.naranja], [49, C.violeta], [60, C.rojo], [74, C.warn]]) s += `<rect x="${p0 + dx}" y="${yr + 12}" width="6" height="24" fill="${c}"/>`;
  s += filete(p0, by - 9, 39, 26, 8);
  // estaño que empieza a correr en la unión
  s += `<path d="M${jx - 16} ${by - 9} Q${jx - 6} ${by - 10} ${jx - 4} ${by - 20} L${jx + 4} ${by - 20} Q${jx + 6} ${by - 10} ${jx + 16} ${by - 9} Z" fill="${ESTANO}" stroke="${C.gris}" stroke-width="0.8"/>`;
  // soldador: punta, caño, cuello y mango, desde arriba a la derecha
  const T = [jx + 9, by - 13];
  let fe = `<path d="M0 -2 L40 -7 L40 7 L0 2 Z" fill="${C.borde}" stroke="${C.gris}" stroke-width="0.9"/>`;
  fe += `<path d="M0 -2 L12 -3.6 L12 3.6 L0 2 Z" fill="${C.surf}"/>`;
  fe += `<rect x="40" y="-7" width="78" height="14" fill="url(#metal)" stroke="${C.gris}" stroke-width="0.9"/>`;
  fe += `<rect x="118" y="-10" width="14" height="20" rx="2" fill="${C.gris}"/>`;
  fe += `<rect x="132" y="-15" width="130" height="30" rx="13" fill="${C.pizarra}"/>`;
  for (let x = 150; x < 234; x += 9) fe += `<rect x="${x}" y="-15" width="4" height="30" fill="${C.ink}"/>`;
  fe += `<path d="M262 0 Q296 0 312 22" fill="none" stroke="${C.ink}" stroke-width="6" stroke-linecap="round"/>`;
  s += sombra(`<g transform="translate(${T[0]} ${T[1]}) rotate(-38)">${fe}</g>`);
  // hilo de estaño desde arriba a la izquierda, tocando la unión del otro lado
  const hilo = `M${jx - 9} ${by - 13} L344 178 Q314 152 276 152 Q246 152 228 134`;
  s += `<path d="${hilo}" fill="none" stroke="${C.gris}" stroke-width="6" stroke-linecap="round"/><path d="${hilo}" fill="none" stroke="${C.claro}" stroke-width="4" stroke-linecap="round"/>`;
  // rótulos
  s += numero(712, 168, 1);
  s += texto(728, 173, t('La punta toca', 'The tip touches'), { peso: 700 });
  s += texto(728, 191, t('pad y pata a la vez', 'pad and leg at once'));
  s += llamadaTinta(708, 186, jx + 13, by - 14);
  s += numero(48, 196, 2);
  s += texto(64, 201, t('El estaño, a la unión,', 'The solder, to the joint,'), { peso: 700 });
  s += texto(64, 219, t('no a la punta', 'not to the tip'));
  s += llamadaTinta(214, 224, 384, 211);
  s += numero(48, 338, 3);
  s += texto(64, 343, t('Sale el estaño, después la punta;', 'Solder off first, then the tip;'), { peso: 700 });
  s += texto(64, 361, t('quieto hasta que se enfríe', 'keep still until it cools'));
  s += texto(530, 361, t('Placa perforada: un pad por agujero', 'Perfboard: one pad per hole'), { color: C.muted });

  // ===== abajo: buena, fría y puente =====
  const py = 390, ph = 254, pw = 284;
  const cajas = [
    [16, t('BUENA:', 'GOOD:'), true, t('Lisa, cubre el pad', 'Smooth, covers the pad'), t('y sube por la pata', 'and climbs the leg')],
    [308, t('FRÍA:', 'COLD:'), false, t('Bolita o granulada:', 'A blob, or grainy:'), t('anda a veces sí, a veces no', 'works only sometimes')],
    [600, t('PUENTE:', 'BRIDGE:'), false, t('Estaño de más une dos pads:', 'Extra solder joins two pads:'), t('sacalo con malla desoldante', 'remove it with desoldering braid')],
  ];
  const yb = py + 152, K = 2.2;
  for (const [x, clave, ok, l1, l2] of cajas) {
    s += `<rect x="${x}" y="${py}" width="${pw}" height="${ph}" rx="14" fill="${C.bg}" stroke="${C.claro}"/>`;
    s += texto(x + 20, py + 30, clave, { tam: 14, peso: 700, color: ok ? C.acc : C.danger });
    s += badge(x + pw - 26, py + 25, ok);
    s += texto(x + 20, py + 220, l1, { peso: 600 });
    s += texto(x + 20, py + 238, l2);
  }
  // buena
  {
    const c = 16 + pw / 2;
    s += placa(c - 110, c + 110, yb, [c], K);
    s += pata(c, yb - 92, yb + 40, 10);
    s += filete(c, yb - 5 * K, 48, 64, 10);
  }
  // fría: bolita apoyada sobre la pata, sin mojar el pad, granulada
  {
    const c = 308 + pw / 2;
    s += placa(c - 110, c + 110, yb, [c], K);
    s += pata(c, yb - 92, yb + 40, 10);
    s += `<ellipse cx="${c}" cy="${yb - 44}" rx="27" ry="27" fill="${ESTANO}" stroke="${C.gris}" stroke-width="1"/>`;
    s += `<path d="M${c - 14} ${yb - 19} Q${c} ${yb - 13} ${c + 14} ${yb - 19}" fill="none" stroke="${C.ink}" stroke-width="1.4"/>`;
    for (const [dx, dy] of [[-14, -52], [-6, -60], [6, -54], [14, -42], [-16, -36], [-2, -40], [10, -30], [2, -26], [-9, -28], [17, -56]])
      s += `<circle cx="${c + dx}" cy="${yb + dy}" r="1.8" fill="${C.gris}"/>`;
    s += `<path d="M${c - 20} ${yb - 60} Q${c - 14} ${yb - 68} ${c - 5} ${yb - 69}" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round"/>`;
  }
  // puente: dos pads unidos por estaño
  {
    const c = 600 + pw / 2, d = 52;
    s += placa(c - 118, c + 118, yb, [c - d, c + d], K * 0.78);
    s += pata(c - d, yb - 80, yb + 34, 9) + pata(c + d, yb - 80, yb + 34, 9);
    s += filete(c - d, yb - 4, 38, 52, 9) + filete(c + d, yb - 4, 38, 52, 9);
    s += `<path d="M${c - d + 18} ${yb - 4} Q${c - 12} ${yb - 30} ${c} ${yb - 28} Q${c + 12} ${yb - 30} ${c + d - 18} ${yb - 4} Z" fill="${ESTANO}" stroke="${C.gris}" stroke-width="1"/>`;
    s += `<ellipse cx="${c}" cy="${yb - 14}" rx="34" ry="24" fill="none" stroke="${C.danger}" stroke-width="2" stroke-dasharray="5 3"/>`;
  }

  s += pie({ ancho: W, alto: H, fuentes: t('Lección 05 · Soldar: cómo se hace, la práctica en la perfboard y los errores típicos.',
    'Lesson 05 · Soldering: how to do it, the perfboard practice and the typical mistakes.') });
  return lienzo({ ancho: W, alto: H, titulo: t('Soldar: la punta, el estaño y cómo tiene que quedar', 'Soldering: the tip, the solder and how it should look'),
    alt: t('La punta del soldador toca a la vez el pad y la pata y el estaño se arrima a la unión desde el otro lado; abajo, una soldadura buena, lisa y cóncava, una fría en bolita granulada y un puente de estaño entre dos pads',
      'The iron tip touches the pad and the leg at once and the solder is fed to the joint from the other side; below, a good joint, smooth and concave, a cold one as a grainy blob, and a solder bridge between two pads') }, s);
});
