// Dónde va cada sensor, en un corte lateral de la sala. Estilo C.
// node tools/diagramas/sensores-en-la-sala.mjs
import {
  C, t, guardar, lienzo, pie, pieAlto, texto, sombra, sombraCable, puntaFlecha, cotaV, llamadaTinta, planta, PLANTA,
} from './estilo.mjs';


guardar('sensores-en-la-sala', 'guias/img/sensores-en-la-sala', () => {
  const W = 900, H = 624 + pieAlto();
  const PISO = 600, TECHO = 76, COPA = 380;
  let s = '';

  // ---------- sala en corte: pared del fondo, techo, piso y paredes cortadas
  s += `<rect x="36" y="${TECHO}" width="${W - 72}" height="${PISO - TECHO}" fill="${C.bg}"/>`;
  s += `<rect x="24" y="64" width="${W - 48}" height="12" fill="${C.surf2}" stroke="${C.claro}"/>`;
  s += `<rect x="24" y="${PISO}" width="${W - 48}" height="12" fill="${C.surf2}" stroke="${C.claro}"/>`;
  s += `<rect x="24" y="76" width="12" height="${PISO - 76}" fill="${C.surf2}" stroke="${C.claro}"/>`;
  s += `<rect x="${W - 36}" y="76" width="12" height="${PISO - 76}" fill="${C.surf2}" stroke="${C.claro}"/>`;

  // ---------- lámpara y su luz
  s += `<path d="M436 160 L704 160 L748 ${COPA} L392 ${COPA} Z" fill="${C.dia}" fill-opacity="0.85"/>`;
  s += `<path d="M450 76 V146 M690 76 V146" stroke="${C.gris}" stroke-width="1.5"/>`;
  s += sombra(`<rect x="430" y="144" width="280" height="16" rx="4" fill="${C.pizarra}"/>`);
  for (let x = 446; x < 700; x += 18) s += `<rect x="${x}" y="158" width="10" height="3" rx="1" fill="${C.dia}"/>`;
  s += texto(570, 136, t('Lámparas', 'Lamps'), { peso: 600, ancla: 'middle' });

  // ---------- plantas
  for (const x of [450, 570, 690]) s += planta(x, PISO, COPA, PLANTA.grande);

  // ---------- Clima: tubo en un poste, a la altura de las plantas, con el BH1750 arriba
  const cx = 510, cy0 = 386, ch = 80;
  s += `<rect x="${cx - 18}" y="${cy0 + 20}" width="4" height="${PISO - cy0 - 20}" fill="${C.gris}"/>`;
  s += sombra(`<rect x="${cx - 14}" y="${cy0}" width="28" height="${ch}" rx="3" fill="${C.surf}" stroke="${C.borde}" stroke-width="1.2"/>`);
  for (const y of [cy0 + 24, cy0 + 56]) s += `<rect x="${cx - 20}" y="${y}" width="10" height="6" rx="1.5" fill="${C.gris}"/>`;
  s += `<rect x="${cx - 7}" y="${cy0 - 8}" width="2" height="8" fill="${C.gris}"/><rect x="${cx + 5}" y="${cy0 - 8}" width="2" height="8" fill="${C.gris}"/>`;
  s += `<rect x="${cx - 13}" y="${cy0 - 14}" width="26" height="6" rx="1.5" fill="${C.violeta}"/>`;
  s += texto(cx + 22, cy0 - 10, t('BH1750: ve las lámparas', 'BH1750: sees the lamps'), { peso: 600 });
  s += texto(196, 252, t('Clima, con su sensor de CO₂:', 'Climate sensor, with CO₂:'), { peso: 700 });
  s += texto(196, 270, t('a la altura de las plantas,', 'at plant height,'));
  s += texto(196, 288, t('lejos del calor, de la salida', 'away from heat, from the gas'));
  s += texto(196, 306, t('del gas y del extractor', 'outlet and from the extractor'));
  s += llamadaTinta(386, 312, cx - 14, cy0 + 16);

  // ---------- salida del CO₂ y extractor, lejos del Clima
  s += sombraCable(`<path d="M790 76 V326" stroke="${C.gris}" stroke-width="9" stroke-linecap="round"/><path d="M790 76 V326" stroke="${C.claro}" stroke-width="5" stroke-linecap="round"/>`);
  for (const [dx, dy, r] of [[-8, 16, 5], [7, 22, 6], [-3, 33, 7], [10, 40, 5]]) s += `<circle cx="${790 + dx}" cy="${326 + dy}" r="${r}" fill="${C.claro}" fill-opacity="0.9"/>`;
  s += texto(778, 316, t('Salida del CO₂', 'CO₂ outlet'), { peso: 600, ancla: 'end' });
  s += sombra(`<rect x="826" y="98" width="38" height="66" rx="5" fill="${C.pizarra}"/>`);
  s += `<circle cx="845" cy="131" r="22" fill="${C.ink}"/>`;
  for (let i = 0; i < 3; i++) s += `<ellipse cx="845" cy="122" rx="5" ry="10" fill="${C.borde}" transform="rotate(${i * 120} 845 131)"/>`;
  s += `<circle cx="845" cy="131" r="4" fill="${C.borde}"/>`;
  s += texto(845, 188, t('Extractor', 'Extractor'), { peso: 600, ancla: 'middle' });

  // ---------- alarma de CO₂: abajo, a 30-45 cm del piso
  const ay = 520;
  s += sombra(`<rect x="212" y="${ay - 16}" width="36" height="32" rx="5" fill="${C.surf}" stroke="${C.borde}" stroke-width="1.2"/>`);
  s += `<circle cx="222" cy="${ay - 5}" r="3" fill="${C.rojo}"/>`;
  for (let i = 0; i < 3; i++) s += `<rect x="232" y="${ay - 9 + i * 6}" width="10" height="2.4" rx="1.2" fill="${C.borde}"/>`;
  s += cotaV(198, ay, PISO);
  s += texto(258, ay - 10, t('Alarma de CO₂', 'CO₂ alarm'), { peso: 700 });
  s += texto(258, ay + 8, t('a 30-45 cm del piso:', '30-45 cm off the floor:'));
  s += texto(258, ay + 26, t('el CO₂ pesa más', 'CO₂ is heavier'));

  // ---------- puerta con el switch en el marco
  s += `<rect x="48" y="214" width="128" height="${PISO - 214}" fill="${C.borde}"/>`;
  s += `<rect x="58" y="224" width="108" height="${PISO - 224}" fill="${C.surf}" stroke="${C.claro}"/>`;
  s += `<rect x="70" y="240" width="84" height="130" rx="3" fill="none" stroke="${C.claro}" stroke-width="2"/><rect x="70" y="390" width="84" height="190" rx="3" fill="none" stroke="${C.claro}" stroke-width="2"/>`;
  s += `<rect x="150" y="414" width="12" height="5" rx="2" fill="${C.gris}"/>`;
  s += `<rect x="167" y="370" width="10" height="20" rx="2" fill="${C.ink}"/>`;
  s += `<circle cx="172" cy="380" r="13" fill="none" stroke="${C.acc}" stroke-width="1.6" stroke-dasharray="4 3"/>`;
  s += texto(190, 378, t('Switch de la puerta,', 'Door switch,'), { peso: 700 });
  s += texto(190, 396, t('fijo en el marco', 'fixed to the frame'));
  // de cerca, visto de arriba
  const zx = 36, zy = 86, zw = 260, zh = 118;
  s += `<path d="M172 367 V${zy + zh}" stroke="${C.acc}" stroke-width="1.4" stroke-dasharray="4 3"/>`;
  s += sombra(`<rect x="${zx}" y="${zy}" width="${zw}" height="${zh}" rx="10" fill="${C.surf}" stroke="${C.acc}" stroke-width="1.4"/>`);
  s += texto(zx + 14, zy + 24, t('Visto de arriba, cerrando:', 'Seen from above, closing:'), { peso: 700 });
  const my = zy + 70;
  s += `<rect x="${zx + 180}" y="${my - 26}" width="66" height="52" fill="${C.borde}"/>`;
  for (let x = zx + 186; x < zx + 246; x += 10) s += `<line x1="${x}" y1="${my + 26}" x2="${x + 10}" y2="${my - 26}" stroke="${C.gris}" stroke-width="1"/>`;
  s += `<rect x="${zx + 154}" y="${my - 14}" width="26" height="28" rx="2" fill="${C.ink}"/>`;
  s += `<rect x="${zx + 138}" y="${my - 4}" width="16" height="8" rx="1.5" fill="url(#metal)" stroke="${C.gris}"/>`;
  s += `<rect x="${zx + 26}" y="${my - 18}" width="104" height="36" rx="2" fill="${C.surf2}" stroke="${C.gris}" stroke-width="1.2"/>`;
  s += puntaFlecha(zx + 132, my + 30, 0, C.acc, 8) + `<path d="M${zx + 96} ${my + 30}H${zx + 126}" stroke="${C.acc}" stroke-width="2"/>`;
  s += texto(zx + 78, my + 5, t('Hoja', 'Door'), { peso: 600, ancla: 'middle' });
  s += texto(zx + 213, my - 32, t('Marco', 'Frame'), { peso: 600, ancla: 'middle' });
  s += texto(zx + 167, my - 20, 'Switch', { peso: 600, ancla: 'middle' });
  s += texto(zx + 150, my + 42, t('Émbolo', 'Plunger'), { color: C.muted, ancla: 'start' });

  s += pie({ ancho: W, alto: H, fuentes: t('Dónde va cada sensor. La altura del CO₂ que dosifica es criterio de esa guía. No a escala.',
    "Where each sensor goes. The dosing CO₂ sensor's height is that guide's own criterion. Not to scale.") });
  return lienzo({ ancho: W, alto: H, titulo: t('Dónde va cada sensor en la sala', 'Where each sensor goes in the room'),
    alt: t('Corte lateral de la sala: el Clima con su sensor de CO₂ a la altura de las plantas y lejos de la salida del gas y del extractor, el BH1750 arriba a la vista de las lámparas, la alarma de CO₂ a 30-45 cm del piso y el switch de la puerta fijo en el marco',
      'Side cutaway of the room: the Climate sensor with its CO₂ sensor at plant height and away from the gas outlet and the extractor, the BH1750 on top in view of the lamps, the CO₂ alarm 30-45 cm off the floor and the door switch fixed to the frame') }, s);
});
