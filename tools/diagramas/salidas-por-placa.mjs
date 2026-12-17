// Las salidas (CH) de la Potencia en las tres placas, como bancos de relés rotulados. Estilo C.
// node tools/diagramas/salidas-por-placa.mjs
import { C, t, guardar, lienzo, pie, pieAlto, texto, sombra } from './estilo.mjs';

const P = 60, X0 = 52, GAP = 18;                 // paso de relé, CH1 y hueco entre los módulos del devkit
const xCHbase = (n, hueco = 0) => X0 + (n - 1) * P + (hueco && n > hueco ? GAP : 0);   // hueco: último CH del primer módulo

// Rótulos de cada grupo de salidas: [desde, hasta, tipo]. «Lámparas» es el grupo de la web; en inglés, «Lamps», como
// la muestra la web (FABRICA_EN de web/src/comun-base.js).
const TIPO = {
  lamp: { fill: C.dia, borde: C.naranja, txt: C.warn, es: 'Lámparas', en: 'Lamps' },
};

function banco(y, { nombre, detalle, n, placas, grupos, hueco = 0 }) {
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
    pl += `<rect x="${x}" y="${by + 9}" width="${P - 12}" height="${bh - 18}" rx="4" fill="${C.azul}"/><rect x="${x + 4}" y="${by + 13}" width="3" height="${bh - 26}" rx="1.5" fill="${C.surf}" fill-opacity=".3"/>`;
    pl += `<text x="${x + (P - 12) / 2 + 2}" y="${by + bh / 2 + 5}" text-anchor="middle" font-size="14" font-weight="700" fill="${C.surf}">CH${c}</text>`;
  }
  s += sombra(pl);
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
  const notas = [
    [t('Qué hace cada CH y si va en NA o NC se elige en el master.', 'What each CH does and whether it goes on NO or NC is chosen in the master.')],
    [t('La Salida N de la web es el CHN.', 'Salida N in the web page is CHN.')],
  ];
  const W = 820, H = 500 + pieAlto(notas);
  let s = '';
  const F = 142;                                  // alto de cada banco
  s += banco(84, {
    nombre: 'ESP32-S3-ETH-8DI-8RO', n: 8, placas: [[1, 8]],
    grupos: [[1, 2, 'lamp']],
  });
  s += banco(84 + F, {
    nombre: 'ESP32-S3-Relay-6CH', n: 6, placas: [[1, 6]],
    grupos: [[1, 2, 'lamp']],
  });
  s += banco(84 + 2 * F, {
    nombre: t('ESP32-WROOM-32 (devkit)', 'ESP32-WROOM-32 devkit'), detalle: { dx: t(216, 216), txt: t('con un módulo de 4 relés y uno de 8', 'with a 4-relay module and an 8-relay one') },
    n: 12, placas: [[1, 4], [5, 12]], hueco: 4,
    grupos: [[1, 4, 'lamp']],
  });

  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('Qué comprar › Equipos de clima; README de Potencia › Salidas configurables.',
      'What to buy › Climate equipment; Power node README › Configurable outputs.'),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('Las salidas de cada placa', 'The outputs of each board'),
    alt: t('Los relés de la Potencia en la 8DI-8RO, la Relay-6CH y el devkit ESP32-WROOM-32, con su módulo de 4 relés (lámparas) y uno de 8: lámparas en CH1-CH4 (módulo de 4)',
      'The Power node relays on the 8DI-8RO, the Relay-6CH and the ESP32-WROOM-32 devkit, with its 4-relay module (lamps) and an 8-relay one: lamps on CH1-CH4 (4-relay module)'),
  }, s);
});
