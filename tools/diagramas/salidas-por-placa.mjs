// Qué hace cada salida (CH) de la Potencia en las tres placas, como bancos de relés rotulados. Estilo C.
// node tools/diagramas/salidas-por-placa.mjs
import { C, t, guardar, lienzo, pie, pieAlto, texto, sombra } from './estilo.mjs';

const P = 60, X0 = 52, GAP = 18;                 // paso de relé, CH1 y hueco entre los módulos del devkit
const xCHbase = (n, hueco = 0) => X0 + (n - 1) * P + (hueco && n > hueco ? GAP : 0);   // hueco: último CH del primer módulo

// Rótulos de cada grupo de salidas: [desde, hasta, tipo]. «Lámparas» es el nombre de la web: queda igual en inglés,
// como en las guías .en (guardar avisa por la tilde).
const TIPO = {
  lamp: { fill: C.dia, borde: C.naranja, txt: C.warn, es: 'Lámparas', en: 'Lámparas' },
  co2: { fill: C.violeta, op: 0.12, borde: C.violeta, txt: C.violeta, es: 'CO₂', en: 'CO₂' },
  libre: { fill: C.accSoft, borde: C.acc, txt: C.acc, es: 'Libres', en: 'Free', uno: ['Libre', 'Free'] },
  sumable: { fill: C.accSoft, borde: C.naranja, txt: C.acc, raya: true, es: 'Libres o Lámparas', en: 'Free or Lámparas' },
};

function banco(y, { nombre, detalle, n, placas, grupos, nc = [], hueco = 0 }) {
  const xCH = (c) => xCHbase(c, hueco);
  let s = texto(X0 - 8, y, nombre, { tam: 15, peso: 700 });
  if (detalle) s += texto(X0 - 8 + detalle.dx, y, detalle.txt, { color: C.muted });
  const by = y + 12, bh = 62;
  // placas
  let pl = '';
  for (const [a, b] of placas) pl += `<rect x="${xCH(a) - 8}" y="${by}" width="${xCH(b) - xCH(a) + P + 4}" height="${bh}" rx="7" fill="${C.pizarra}"/>`;
  // relés
  for (let c = 1; c <= n; c++) {
    const x = xCH(c);
    pl += `<rect x="${x}" y="${by + 9}" width="${P - 12}" height="${bh - 18}" rx="4" fill="${C.azul}"/><rect x="${x + 4}" y="${by + 13}" width="3" height="${bh - 26}" rx="1.5" fill="#fff" fill-opacity=".3"/>`;
    pl += `<text x="${x + (P - 12) / 2 + 2}" y="${by + bh / 2 + 5}" text-anchor="middle" font-size="14" font-weight="700" fill="#fff">CH${c}</text>`;
  }
  s += sombra(pl);
  for (const c of nc) {
    const x = xCH(c) + P - 12;
    s += `<rect x="${x - 22}" y="${by - 2}" width="30" height="18" rx="9" fill="${C.danger}"/><text x="${x - 7}" y="${by + 11.5}" text-anchor="middle" font-size="13" font-weight="700" fill="#fff">NC</text>`;
  }
  // rótulos de grupo
  const ry = by + bh + 8;
  for (const [a, b, tipo] of grupos) {
    const k = TIPO[tipo], x = xCH(a) - 2, w = xCH(b) - xCH(a) + P - 8;
    s += `<rect x="${x}" y="${ry}" width="${w}" height="24" rx="6" fill="${k.fill}"${k.op ? ` fill-opacity="${k.op}"` : ''} stroke="${k.borde}" stroke-width="1.3"${k.raya ? ' stroke-dasharray="5 3"' : ''}/>`;
    const txt = a === b && k.uno ? t(...k.uno) : t(k.es, k.en);
    s += `<text x="${x + w / 2}" y="${ry + 16.5}" text-anchor="middle" font-size="13" font-weight="600" fill="${k.txt}">${txt}</text>`;
  }
  return s;
}

guardar('salidas-por-placa', 'guias/img/salidas-por-placa', () => {
  const W = 820, H = 528 + pieAlto();
  let s = '';
  const F = 142;                                  // alto de cada banco
  s += banco(84, {
    nombre: 'ESP32-S3-ETH-8DI-8RO', n: 8, placas: [[1, 8]], nc: [8],
    grupos: [[1, 2, 'lamp'], [3, 4, 'sumable'], [5, 6, 'libre'], [7, 7, 'co2'], [8, 8, 'libre']],
  });
  s += banco(84 + F, {
    nombre: 'ESP32-S3-Relay-6CH', n: 6, placas: [[1, 6]],
    grupos: [[1, 2, 'lamp'], [3, 4, 'sumable'], [5, 5, 'libre'], [6, 6, 'co2']],
  });
  s += banco(84 + 2 * F, {
    nombre: t('Devkit WROOM', 'WROOM devkit'), detalle: { dx: t(126, 126), txt: t('con un módulo de 4 relés y uno de 8', 'with a 4-relay module and an 8-relay one') },
    n: 12, placas: [[1, 4], [5, 12]], nc: [8], hueco: 4,
    grupos: [[1, 4, 'lamp'], [5, 6, 'libre'], [7, 7, 'co2'], [8, 8, 'libre'], [9, 12, 'libre']],
  });

  s += texto(X0 - 8, 496, t('De fábrica. Las libres son para los equipos de clima; CH8 viene en COM-NC.',
    'Factory defaults. The free ones are for the climate equipment; CH8 comes on COM-NC.'));
  s += texto(X0 - 8, 515, t('La Salida N de la web es el CHN.', 'Output N (Salida N) in the web page is CHN.'), { color: C.muted });
  s += pie({
    ancho: W, alto: H,
    fuentes: t('guía Qué comprar, «Equipos de clima»; README de Potencia, «Salidas configurables».',
      'What to buy guide, "Climate equipment"; Power node README, "Configurable outputs".'),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('Qué hace cada salida, según la placa', 'What each output does, by board'),
    alt: t('Las salidas de la Potencia en la 8DI-8RO, la Relay-6CH y el devkit WROOM, con su módulo de 4 relés (lámparas) y uno de 8: lámparas, CO₂ y libres',
      'The Power node outputs on the 8DI-8RO, the Relay-6CH and the WROOM devkit, with its 4-relay module (lamps) and an 8-relay one: lamps, CO₂ and free'),
  }, s);
});
