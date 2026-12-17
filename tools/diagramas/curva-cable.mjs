// La curva del cable antes del prensacables (drip loop), con entrada por abajo y de costado. Estilo C.
// node tools/diagramas/curva-cable.mjs
import { C, t, guardar, lienzo, pie, pieAlto, texto, caja, tornillo, cablePlano, sombra, sombraCable, llamada } from './estilo.mjs';

// Gota de agua con la punta arriba, centrada en (x, y).
const gota = (x, y, k = 1) => `<path d="M${x} ${y - 8 * k} C${x + 5.5 * k} ${y - 1.5 * k} ${x + 5.5 * k} ${y + 5 * k} ${x} ${y + 5 * k} C${x - 5.5 * k} ${y + 5 * k} ${x - 5.5 * k} ${y - 1.5 * k} ${x} ${y - 8 * k} Z" fill="${C.azul}" stroke="${C.surf}" stroke-width="1.2"/>`;

// Prensacables: tuerca y cúpula, con la salida del cable en (x, y). dir: 'abajo' o 'der'.
function prensacables(x, y, dir) {
  const v = dir === 'abajo';
  const r = (cx, cy, w, h, f, rx = 2) => (v ? `<rect x="${cx - w / 2}" y="${cy}" width="${w}" height="${h}" rx="${rx}" fill="${f}"/>`
    : `<rect x="${cx}" y="${cy - w / 2}" width="${h}" height="${w}" rx="${rx}" fill="${f}"/>`);
  const [ax, ay] = v ? [x, y - 22] : [x - 22, y];   // arranque, contra la caja
  let s = r(ax, ay, 34, 10, C.gris) + (v ? r(ax, ay + 10, 26, 12, C.muted, 5) : r(ax + 10, ay, 26, 12, C.muted, 5));
  s += v ? `<path d="M${ax - 13} ${ay + 15}h26" stroke="${C.surf}" stroke-opacity=".3"/>` : `<path d="M${ax + 15} ${ay - 13}v26" stroke="${C.surf}" stroke-opacity=".3"/>`;
  return sombra(s);
}

guardar('curva-cable', 'guias/img/curva-cable', () => {
  const W = 760, H = 470 + pieAlto();
  const BX = 250, BY = 78, BW = 230, BH = 200;
  const GA = { x: 330, y: BY + BH + 22 };      // salida del prensacables de abajo
  const GB = { x: BX + BW + 22, y: 214 };       // salida del de costado
  let s = '';

  s += caja(BX, BY, BW, BH);
  s += `<rect x="${BX + 12}" y="${BY + 12}" width="${BW - 24}" height="${BH - 24}" rx="6" fill="none" stroke="${C.borde}"/>`;
  for (const [x, y] of [[BX + 24, BY + 24], [BX + BW - 24, BY + 24], [BX + 24, BY + BH - 24], [BX + BW - 24, BY + BH - 24]]) s += tornillo(x, y);
  s += texto(BX + BW / 2, BY + 96, t('Caja IP65', 'IP65 box'), { tam: 16, peso: 700, ancla: 'middle' });
  s += texto(BX + BW / 2, BY + 118, t('Un prensacables', 'One cable gland'), { ancla: 'middle', color: C.muted });
  s += texto(BX + BW / 2, BY + 136, t('por cable', 'per cable'), { ancla: 'middle', color: C.muted });

  // Cables: bajan, hacen la curva por debajo de la entrada y suben al prensacables.
  const dA = `M110 70 V292 C110 372 168 398 214 398 C270 398 ${GA.x} 366 ${GA.x} ${GA.y}`;
  const dB = `M680 70 V262 C680 336 650 364 614 364 C572 364 546 336 546 296 C546 244 530 ${GB.y} ${GB.x} ${GB.y}`;
  s += sombraCable(cablePlano(dA, 'negro', 6) + cablePlano(dB, 'negro', 6));
  s += prensacables(GA.x, GA.y, 'abajo') + prensacables(GB.x, GB.y, 'der');

  // Agua: corre por el cable y gotea en lo más bajo.
  for (const y of [132, 196, 252]) s += gota(110, y) + gota(680, y);
  s += gota(214, 418) + gota(214, 440, 0.8) + gota(614, 384) + gota(614, 406, 0.8);

  s += texto(126, 160, t('El agua corre', 'Water runs'), { color: C.azul });
  s += texto(126, 179, t('por el cable', 'along the cable'), { color: C.azul });
  s += texto(240, 432, t('y gotea en lo más bajo de la curva,', 'and drips at the lowest point of the loop,'), { color: C.azul });
  s += texto(240, 451, t('antes de llegar al prensacables', 'before it reaches the cable gland'), { color: C.azul });

  s += llamada(GA.x + 14, GA.y - 10, 372, 324) + texto(378, 329, negr(t('Prensacables, por abajo', 'Cable gland, from below')));
  s += llamada(GB.x - 8, GB.y - 14, 528, 178) + texto(534, 174, negr(t('O de costado', 'Or from the side')));

  s += pie({
    ancho: W, alto: H,
    fuentes: t('Montaje en una sala húmeda › Cables. No a escala.', 'Mounting in a humid room › Cables. Not to scale.'),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('La curva del cable antes del prensacables', 'The cable loop before the cable gland'),
    alt: t('La curva del cable antes del prensacables: el agua gotea en lo más bajo', 'The cable loop before the cable gland: water drips at the lowest point'),
  }, s);
});

function negr(s) { return `<tspan font-weight="600">${s}</tspan>`; }
