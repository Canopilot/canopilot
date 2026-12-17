// Unir cables: la protoboard por dentro, la placa perforada con el devkit en tiras hembra y los Wago 221. Estilo C.
// node tools/diagramas/14-protoboard-wago.mjs
import {
  C, t, guardar, lienzo, pie, pieAlto, texto, panel, sombra, sombraCable, cablePlano, devkit, r1, puntaFlecha, cotaH,
  llamadaTinta,
} from './estilo.mjs';

const muestra = (x, y, col) => `<rect x="${x}" y="${y - 10}" width="22" height="12" rx="3" fill="${col}" fill-opacity="0.35" stroke="${col}" stroke-width="1.5"/>`;
// Cobre pelado: hilos finos.
function cobre(x0, x1, y, h) {
  let s = `<rect x="${x0}" y="${y - h / 2}" width="${x1 - x0}" height="${h}" rx="${h / 3}" fill="${C.naranja}"/>`;
  for (let i = 1; i < 4; i++) s += `<line x1="${x0}" y1="${r1(y - h / 2 + (i * h) / 4)}" x2="${x1 - 2}" y2="${r1(y - h / 2 + (i * h) / 4)}" stroke="${C.dia}" stroke-opacity="0.6" stroke-width="1"/>`;
  return s;
}
// Wago 221 de costado, cortado por una entrada: abierta (palanca arriba) o cerrada, con su cable.
function wagoLado(x, y, abierta, color) {
  const L = 92, A = 42, yc = y + 24;
  let s = '';
  // cable: aislación y cobre (hasta el fondo si está cerrada; entrando si está abierta)
  const fin = abierta ? x + 30 : x + 70;
  const ais = abierta ? x - 34 : x + 4;
  s += sombraCable(cablePlano(`M${ais - (abierta ? 40 : 70)} ${yc} H${ais}`, color, 12));
  s += cobre(ais, fin, yc, 7);
  // cuerpo transparente, resorte y tope
  s += `<rect x="${x}" y="${y}" width="${L}" height="${A}" rx="7" fill="${C.surf2}" fill-opacity="0.55" stroke="${C.borde}" stroke-width="1.4"/>`;
  s += `<path d="M${x + 30} ${y + 10} L${x + 58} ${y + 10} L${x + 52} ${yc - (abierta ? 10 : 4)}" fill="none" stroke="${C.gris}" stroke-width="2.4" stroke-linejoin="round"/>`;
  s += `<rect x="${x + 72}" y="${y + 12}" width="5" height="24" fill="${C.gris}"/>`;
  s += `<rect x="${x - 1}" y="${yc - 8}" width="4" height="16" fill="${C.pizarra}" fill-opacity="0.5"/>`;
  // palanca naranja, con el eje atrás
  const px = x + L - 10, py = y + 2;
  s += `<g transform="rotate(${abierta ? 50 : 0} ${px} ${py})"><rect x="${x + 6}" y="${py - 10}" width="${px - x - 2}" height="11" rx="4" fill="${C.naranja}"/><rect x="${x + 10}" y="${py - 8}" width="30" height="2.4" rx="1.2" fill="${C.surf}" fill-opacity="0.4"/></g>`;
  s += `<circle cx="${px}" cy="${py - 4}" r="3" fill="${C.warn}"/>`;
  if (abierta) s += puntaFlecha(x + 16, yc - 16, 0, C.acc, 9) + `<path d="M${x - 24} ${yc - 16} H${x + 10}" stroke="${C.acc}" stroke-width="2"/>`;
  return s;
}
// Wago 221 de tres entradas visto de arriba, con los cables que bajan.
function wagoArriba(x, y, color) {
  const P = 26, w = 3 * P, h = 64;
  let s = '';
  const cables = [0, 1, 2].map((i) => x + P / 2 + i * P);
  s += sombraCable(cables.map((cx) => cablePlano(`M${cx} ${y + h} V${y + h + 64}`, color, 8)).join(''));
  for (const cx of cables) s += `<rect x="${cx - 3.5}" y="${y + 40}" width="7" height="${h - 40}" rx="1.5" fill="${C.naranja}"/><path d="M${cx - 1.2} ${y + 41}V${y + h}M${cx + 1.2} ${y + 41}V${y + h}" stroke="${C.dia}" stroke-opacity="0.6"/>`;
  s += sombra(`<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="7" fill="${C.surf2}" fill-opacity="0.6" stroke="${C.borde}" stroke-width="1.4"/>`);
  for (const cx of cables) s += `<rect x="${cx - 9}" y="${y + 5}" width="18" height="30" rx="4" fill="${C.naranja}"/><rect x="${cx - 6}" y="${y + 9}" width="3" height="20" rx="1.5" fill="${C.surf}" fill-opacity="0.35"/>`;
  return s;
}

guardar('14-protoboard-wago', 'aprender/img/14-protoboard-wago', () => {
  const W = 900, H = 650 + pieAlto();
  let s = '';

  // ===== protoboard por dentro =====
  s += panel({ x: 16, y: 58, w: 428, h: 330, clave: t('Protoboard:', 'Breadboard:'), titulo: t('por dentro', 'on the inside'), sub: t('Para probar; un Dupont se sale con un tirón', 'For testing; a Dupont pulls out with a tug') });
  {
    const x0 = 36, y0 = 116, p = 15, n = 24, cx = (i) => x0 + 22 + i * p;
    const rieles = [y0 + 18, y0 + 33], ae = [0, 1, 2, 3, 4].map((k) => y0 + 56 + k * p), fj = [0, 1, 2, 3, 4].map((k) => y0 + 140 + k * p);
    s += sombra(`<rect x="${x0}" y="${y0}" width="${40 + (n - 1) * p}" height="${fj[4] + 16 - y0}" rx="6" fill="${C.surf}" stroke="${C.claro}"/>`);
    const xa = cx(0) - 6, xb = cx(n - 1) + 6;
    s += `<path d="M${xa} ${y0 + 9}H${xb}" stroke="${C.rojo}" stroke-width="2"/><path d="M${xa} ${y0 + 42}H${xb}" stroke="${C.azul}" stroke-width="2"/>`;
    s += texto(x0 + 8, y0 + 22, '+', { tam: 11, peso: 700, color: C.rojo, ancla: 'middle' });
    s += texto(x0 + 8, y0 + 38, '−', { tam: 11, peso: 700, color: C.azul, ancla: 'middle' });
    s += `<rect x="${xa}" y="${ae[4] + 9}" width="${xb - xa}" height="${fj[0] - ae[4] - 18}" rx="3" fill="${C.surf2}"/>`;
    // tiras de metal (por dentro), en un solo path
    let d = rieles.map((y) => `M${xa} ${y - 4}h${xb - xa}v8h${xa - xb}z`).join('');
    for (let i = 0; i < n; i++) for (const g of [ae, fj]) d += `M${cx(i) - 4} ${g[0] - 6}h8v${g[4] - g[0] + 12}h-8z`;
    s += `<path d="${d}" fill="${C.claro}"/>`;
    // las dos que se marcan: un grupo de 5 y un riel
    const ig = 9;
    s += `<rect x="${cx(ig) - 5}" y="${ae[0] - 7}" width="10" height="${ae[4] - ae[0] + 14}" rx="3.5" fill="${C.verde}" fill-opacity="0.35" stroke="${C.verde}" stroke-width="1.5"/>`;
    s += `<rect x="${xa}" y="${rieles[0] - 5}" width="${xb - xa}" height="10" rx="3.5" fill="${C.rojo}" fill-opacity="0.25" stroke="${C.rojo}" stroke-width="1.5"/>`;
    // agujeros: un patrón para la zona central y otro, con un hueco cada 6, para los rieles
    const ag = (id, w, y1) => `<pattern id="${id}" x="${cx(0) - p / 2}" y="${y1 - p / 2}" width="${w}" height="${p}" patternUnits="userSpaceOnUse">` +
      Array.from({ length: w / p - (w > p ? 1 : 0) }, (_, i) => `<rect x="${p / 2 - 2.5 + i * p}" y="${p / 2 - 2.5}" width="5" height="5" rx="1" fill="${C.pizarra}"/>`).join('') + '</pattern>';
    s += `<defs>${ag('l5-ag', p, ae[0])}${ag('l5-ag2', p, fj[0])}${ag('l5-riel', 6 * p, rieles[0])}</defs>`;
    const filas = (id, y1, k) => `<rect x="${cx(0) - p / 2}" y="${y1 - p / 2}" width="${n * p}" height="${k * p}" fill="url(#${id})"/>`;
    s += filas('l5-riel', rieles[0], 2) + filas('l5-ag', ae[0], 5) + filas('l5-ag2', fj[0], 5);
    const yl = fj[4] + 38;
    s += muestra(x0, yl, C.verde) + texto(x0 + 30, yl, t('Cada grupo de 5 en línea: unido', 'Each group of 5 in a line: joined'));
    s += muestra(x0, yl + 22, C.rojo) + texto(x0 + 30, yl + 22, t('Cada riel largo: unido', 'Each long rail: joined'));
  }

  // ===== placa perforada =====
  s += panel({ x: 456, y: 58, w: 428, h: 330, clave: t('Placa perforada:', 'Perfboard:'), titulo: t('la protoboard, soldada', 'the breadboard, soldered') });
  {
    const k = 0.6, p = 14 * k, bx = 476, by = 104, cols = 16, filas = 24;
    const dk = devkit(0, 0);
    const dx = 770, dy = 108;
    const sx = [bx + 21, bx + 21 + 144 * k];          // tiras a la medida del devkit
    const sy = by + 26;
    s += sombra(`<rect x="${bx}" y="${by}" width="${cols * p + 8}" height="${filas * p + 8}" rx="4" fill="${C.warnSoft}" stroke="${C.warn}" stroke-opacity="0.5"/>`);
    s += `<defs><pattern id="l5-pad" x="${bx + 4}" y="${by + 4}" width="${p}" height="${p}" patternUnits="userSpaceOnUse"><circle cx="${p / 2}" cy="${p / 2}" r="2.7" fill="${C.naranja}"/><circle cx="${p / 2}" cy="${p / 2}" r="0.9" fill="${C.warnSoft}"/></pattern></defs>`;
    s += `<rect x="${bx + 4}" y="${by + 4}" width="${r1(cols * p)}" height="${r1(filas * p)}" fill="url(#l5-pad)"/>`;
    for (const x of sx) {
      s += `<rect x="${r1(x - 4.5)}" y="${r1(sy - 4.5)}" width="9" height="${r1(15 * p)}" rx="1.5" fill="${C.ink}"/>`;
      for (let j = 0; j < 15; j++) s += `<rect x="${r1(x - 1.5)}" y="${r1(sy - 1.5 + j * p)}" width="3" height="3" fill="${C.gris}"/>`;
    }
    // bornera de dos tornillos, chica (la de estilo.mjs trae tornillos de 8 de radio)
    const b = { borne: [0, 1].map((i) => ({ x: bx + 58 + i * 16, y: by + filas * p - 14 })) };
    s += sombraCable(cablePlano(`M${b.borne[0].x} ${b.borne[0].y + 8} V${by + filas * p + 46}`, 'rojo', 5) +
      cablePlano(`M${b.borne[1].x} ${b.borne[1].y + 8} V${by + filas * p + 46}`, 'negro', 5));
    s += `<rect x="${b.borne[0].x - 11}" y="${b.borne[0].y - 9}" width="38" height="18" rx="3" fill="${C.azul}"/>`;
    for (const q of b.borne) s += `<circle cx="${q.x}" cy="${q.y}" r="5" fill="url(#metal)" stroke="${C.gris}" stroke-width="0.8"/><line x1="${q.x - 3}" y1="${q.y + 2}" x2="${q.x + 3}" y2="${q.y - 2}" stroke="${C.muted}" stroke-width="1.4" stroke-linecap="round"/>`;
    // devkit aparte, a escala, con la flecha a las tiras
    s += `<g transform="translate(${dx} ${dy}) scale(${k})">${dk.svg}</g>`;
    s += `<path d="M${dx - 6} 226 C${dx - 40} 226 ${dx - 60} 226 ${sx[1] + 12} 226" fill="none" stroke="${C.acc}" stroke-width="2"/>` + puntaFlecha(sx[1] + 8, 226, 180, C.acc, 9);
    s += texto(686, 248, t('Se enchufa y se saca', 'Plugs in and out'), { peso: 600, ancla: 'middle', color: C.acc });
    s += texto(632, 168, t('Tiras hembra,', 'Female strips,'), { peso: 600 });
    s += texto(632, 186, t('soldadas', 'soldered'));
    s += llamadaTinta(628, 172, sx[1] + 5, 172);
    s += texto(570, 330, t('Bornera: entra la fuente', 'Screw terminal: power in'), { peso: 600 });
    s += llamadaTinta(566, 326, b.borne[1].x + 8, b.borne[1].y);
    s += texto(dx + 50, 346, 'Devkit', { color: C.muted, ancla: 'middle' });
    s += texto(476, 372, t('Un pad de cobre por agujero, ninguno unido', 'One copper pad per hole, none joined'), { color: C.muted });
  }

  // ===== Wago 221 =====
  s += panel({ x: 16, y: 400, w: 868, h: 250, clave: 'Wago 221:', titulo: t('uno para +5 V y otro para GND', 'one for +5 V and one for GND'),
    sub: t('Para los cables de 0,5 y 1 mm² de la fuente', 'For the 0.5 and 1 mm² power wires') });
  {
    const y = 500;
    // pelar 11 mm (6 px por mm)
    s += cablePlano(`M40 ${y + 24} H150`, 'rojo', 14);
    s += cobre(150, 216, y + 24, 8);
    s += cotaH(150, 216, y - 2);
    s += texto(183, y - 12, t('Pelá 11 mm', 'Strip 11 mm'), { peso: 700, ancla: 'middle', color: C.acc });
    // abierta y cerrada
    s += wagoLado(380, y, true, 'rojo');
    s += texto(330, y + 92, t('Palanca arriba:', 'Lever up:'), { peso: 700 });
    s += texto(330, y + 110, t('metés el cable', 'push the wire'));
    s += texto(330, y + 128, t('hasta el fondo', 'all the way in'));
    s += wagoLado(560, y, false, 'rojo');
    s += texto(516, y + 92, t('Palanca abajo: queda.', 'Lever down: it holds.'), { peso: 700 });
    s += texto(516, y + 110, t('Por la ventanita, el cobre', 'Through the window: copper'));
    s += texto(516, y + 128, t('al fondo y nada afuera', 'all the way in, none outside'));
    // los dos Wago
    s += wagoArriba(714, 462, 'rojo') + wagoArriba(802, 462, 'negro');
    s += texto(753, 452, '+5 V', { peso: 700, color: C.rojo, ancla: 'middle' });
    s += texto(841, 452, 'GND', { peso: 700, ancla: 'middle' });
    s += texto(797, 616, t('En cada uno: 1 entrada', 'In each: 1 input'), { ancla: 'middle' });
    s += texto(797, 634, t('y 2 salidas a dos nodos', 'and 2 outputs to two nodes'), { ancla: 'middle' });
  }

  s += pie({ ancho: W, alto: H, fuentes: t('Lección 14 · Unir cables › Teoría mínima y Práctica; WAGO 221-415 (pelado de 11 mm).',
    'Lesson 14 · Joining wires › Core theory and Practice; WAGO 221-415 (11 mm strip length).') });
  return lienzo({ ancho: W, alto: H, titulo: t('Protoboard, placa perforada y Wago', 'Breadboard, perfboard and Wago'),
    alt: t('La protoboard por dentro, con cada grupo de 5 agujeros unido y los rieles largos; la placa perforada con pads sueltos, el devkit que se enchufa en dos tiras hembra soldadas y la bornera de la fuente; y el Wago 221: se pela 11 mm, palanca arriba, cable hasta el fondo, palanca abajo, uno para +5 V y otro para GND',
      'The breadboard on the inside, with each group of 5 holes joined and the long rails; the perfboard with separate pads, the devkit that plugs into two soldered female strips and the power screw terminal; and the Wago 221: strip 11 mm, lever up, wire all the way in, lever down, one for +5 V and one for GND') }, s);
});
