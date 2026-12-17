// La cadena del CO₂: garrafa › regulador › tramo corto › electroválvula › espiga › manguera a la sala. Estilo C.
// node tools/diagramas/15-garrafa.mjs
import { C, t, guardar, lienzo, pie, pieAlto, texto, nota, sombra, sombraCable, cablePlano, r1, puntaFlecha, cotaV } from './estilo.mjs';

// ---------- primitivas propias (estilo.mjs no tiene manguera ni accesorios de gas)
// Manguera: tubo gris con luz.
const manguera = (d, w = 11) =>
  `<path d="${d}" fill="none" stroke="${C.gris}" stroke-width="${w}" stroke-linecap="round"/>` +
  `<path d="${d}" fill="none" stroke="${C.claro}" stroke-width="${w - 4}" stroke-linecap="round"/>` +
  `<path d="${d}" fill="none" stroke="${C.surf}" stroke-opacity="0.8" stroke-width="1.6" stroke-linecap="round" transform="translate(0 -1.6)"/>`;
// Púa horizontal: base en x, apunta a dir (+1 derecha, -1 izquierda), largo L, alto h; n conos que se angostan
// hacia la punta, cada uno con su escalón (lo que agarra la manguera).
function pua(x, y, dir, L, h = 9, k = 1, n = 3) {
  const R = h / 2, rm = h * 0.3, p = L / n;
  const arriba = [];
  for (let i = 0; i < n; i++) arriba.push([x + dir * p * i, -rm], [x + dir * p * i, -R], [x + dir * p * (i + 1), -rm]);
  const pts = [...arriba, ...arriba.slice().reverse().map(([px, dy]) => [px, -dy])];
  return `<path d="M${pts.map(([px, dy]) => `${r1(px)} ${r1(y + dy)}`).join(' L')} Z" fill="url(#metal)" stroke="${C.gris}" stroke-width="${0.9 * k}" stroke-linejoin="round"/>`;
}
// Tuerca hexagonal vista de costado (tres caras).
const hex = (x, y, w, h) => `<rect x="${x}" y="${y - h / 2}" width="${w}" height="${h}" rx="1.5" fill="url(#metal)" stroke="${C.gris}"/>` +
  `<path d="M${x} ${y - h / 6}h${w}M${x} ${y + h / 6}h${w}" stroke="${C.gris}" stroke-width="0.8"/>`;
// Rosca: rayitas inclinadas.
function rosca(x, y, w, h, k = 1) {
  let s = `<rect x="${x}" y="${y - h / 2}" width="${w}" height="${h}" fill="url(#metal)" stroke="${C.gris}" stroke-width="${0.8 * k}"/>`;
  for (let i = 3 * k; i < w; i += 4 * k) s += `<line x1="${x + i}" y1="${y - h / 2}" x2="${x + i - 2.5 * k}" y2="${y + h / 2}" stroke="${C.gris}" stroke-width="${0.9 * k}"/>`;
  return s;
}
// Abrazadera de sinfín sobre una manguera vertical u horizontal: banda y caja del tornillo.
const abrazadera = (x, y, h, k = 1) =>
  `<rect x="${x - 3 * k}" y="${y - h / 2}" width="${6 * k}" height="${h}" rx="${1.5 * k}" fill="url(#metal)" stroke="${C.gris}" stroke-width="${0.9 * k}"/>` +
  `<rect x="${x - 5 * k}" y="${y - h / 2 - 5 * k}" width="${10 * k}" height="${7 * k}" rx="${1.5 * k}" fill="url(#metal)" stroke="${C.gris}" stroke-width="${0.9 * k}"/>`;
// Burbujas: la marca de «agua con jabón acá».
const burbujas = (x, y) => [[0, 0, 4], [6.5, -4, 2.8], [5, 4.5, 2]].map(([dx, dy, r]) =>
  `<circle cx="${x + dx}" cy="${y + dy}" r="${r}" fill="${C.infoSoft}" stroke="${C.azul}" stroke-width="1.3"/>`).join('');

guardar('15-garrafa', 'aprender/img/15-garrafa', () => {
  const W = 900, H = 640 + pieAlto();
  const PISO = 612;
  let s = `<defs><linearGradient id="g15c" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="${C.gris}"/><stop offset="0.28" stop-color="${C.borde}"/><stop offset="1" stop-color="${C.pizarra}"/></linearGradient></defs>`;

  // ---------- pared y piso
  s += `<rect x="24" y="64" width="18" height="${PISO - 64}" fill="${C.surf2}" stroke="${C.claro}"/>`;
  s += `<rect x="24" y="${PISO}" width="${W - 48}" height="12" fill="${C.surf2}"/><path d="M24 ${PISO}H${W - 24}" stroke="${C.borde}" stroke-width="1.4"/>`;

  // ---------- garrafa
  const gx = 70, gw = 100, gc = gx + gw / 2, hombro = 300, cuello = 250;
  s += sombra(`<path d="M${gx} ${hombro} C${gx} ${hombro - 38} ${gc - 24} ${cuello + 2} ${gc - 14} ${cuello} L${gc + 14} ${cuello} C${gc + 24} ${cuello + 2} ${gx + gw} ${hombro - 38} ${gx + gw} ${hombro} L${gx + gw} ${PISO - 8} Q${gx + gw} ${PISO} ${gx + gw - 8} ${PISO} L${gx + 8} ${PISO} Q${gx} ${PISO} ${gx} ${PISO - 8} Z" fill="url(#g15c)" stroke="${C.pizarra}" stroke-width="1.2"/>`);
  s += `<rect x="${gx + 18}" y="${hombro - 6}" width="6" height="${PISO - hombro - 20}" rx="3" fill="${C.surf}" fill-opacity="0.22"/>`;
  s += texto(gc, 470, 'CO₂', { tam: 24, peso: 700, ancla: 'middle', color: C.surf });
  s += texto(gc, 494, t('Garrafa', 'Cylinder'), { tam: 14, peso: 600, ancla: 'middle', color: C.surf });
  // cuello, llave y volante
  s += `<rect x="${gc - 14}" y="${cuello - 14}" width="28" height="16" rx="2" fill="${C.pizarra}"/>`;
  s += `<rect x="${gc - 18}" y="200" width="36" height="${cuello - 14 - 200}" rx="3" fill="url(#metal)" stroke="${C.gris}"/>`;
  s += `<rect x="${gc + 18}" y="208" width="14" height="18" fill="url(#metal)" stroke="${C.gris}"/>`;
  s += `<rect x="${gc - 4}" y="188" width="8" height="12" fill="url(#metal)" stroke="${C.gris}"/>`;
  s += `<rect x="${gc - 28}" y="174" width="56" height="15" rx="4" fill="${C.pizarra}"/>`;
  for (let x = gc - 22; x <= gc + 22; x += 5.5) s += `<line x1="${x}" y1="176" x2="${x}" y2="187" stroke="${C.gris}" stroke-width="1.4"/>`;
  s += texto(gc, 164, t('Llave manual', 'Hand valve'), { peso: 600, ancla: 'middle' });

  // ---------- sujeción a 2/3 de la altura
  const ySuj = Math.round(PISO - (2 / 3) * (PISO - cuello));
  s += `<rect x="42" y="${ySuj - 13}" width="9" height="26" rx="2" fill="url(#metal)" stroke="${C.gris}"/>`;
  s += `<path d="M51 ${ySuj} H${gx}" stroke="${C.naranja}" stroke-width="7"/>`;
  s += `<path d="M${gx - 1} ${ySuj - 6} Q${gc} ${ySuj + 2} ${gx + gw + 1} ${ySuj - 6} V${ySuj + 6} Q${gc} ${ySuj + 14} ${gx - 1} ${ySuj + 6} Z" fill="${C.naranja}" stroke="${C.warn}" stroke-width="1"/>`;
  s += cotaV(192, ySuj, PISO, C.acc, 8);
  s += texto(204, ySuj + 90, t('Sujeta a ≈ 2/3', 'Strapped at ≈ 2/3'), { peso: 600, color: C.acc });
  s += texto(204, ySuj + 108, t('de su altura', 'of its height'), { color: C.acc });

  // ---------- regulador: tuerca, cuerpo, reloj y caudalímetro
  const yR = 217;
  s += hex(152, yR, 18, 26);
  s += sombra(`<rect x="170" y="${yR - 18}" width="76" height="36" rx="14" fill="url(#metal)" stroke="${C.gris}" stroke-width="1.2"/>`);
  // reloj
  const rx = 206, ry = 146, R = 30;
  s += `<rect x="${rx - 4}" y="${ry + R - 2}" width="8" height="${yR - 18 - ry - R + 2}" fill="url(#metal)" stroke="${C.gris}"/>`;
  s += sombra(`<circle cx="${rx}" cy="${ry}" r="${R}" fill="${C.pizarra}"/>`) + `<circle cx="${rx}" cy="${ry}" r="${R - 5}" fill="${C.surf}"/>`;
  for (let i = 0; i <= 10; i++) {
    const a = ((135 + i * 27) * Math.PI) / 180, r0 = i % 5 ? 19 : 16.5;
    s += `<line x1="${r1(rx + r0 * Math.cos(a))}" y1="${r1(ry + r0 * Math.sin(a))}" x2="${r1(rx + 22 * Math.cos(a))}" y2="${r1(ry + 22 * Math.sin(a))}" stroke="${i > 8 ? C.rojo : C.ink}" stroke-width="${i % 5 ? 1.2 : 2}"/>`;
  }
  s += `<line x1="${rx}" y1="${ry}" x2="${rx + 13}" y2="${ry - 11}" stroke="${C.rojo}" stroke-width="2.2" stroke-linecap="round"/><circle cx="${rx}" cy="${ry}" r="3" fill="${C.ink}"/>`;
  s += texto(rx, ry - R - 8, t('Reloj', 'Gauge'), { peso: 600, ancla: 'middle' });
  // caudalímetro: tubo transparente con la bolita y la perilla arriba
  const qx = 258, qw = 22;
  s += sombra(`<rect x="246" y="${yR - 22}" width="46" height="44" rx="6" fill="url(#metal)" stroke="${C.gris}" stroke-width="1.2"/>`);
  s += `<rect x="${qx}" y="108" width="${qw}" height="${yR - 22 - 108}" fill="${C.infoSoft}" stroke="${C.borde}" stroke-width="1.2"/>`;
  for (let y = 116; y < yR - 26; y += 9) s += `<line x1="${qx + 2}" y1="${y}" x2="${qx + (y % 18 < 9 ? 10 : 7)}" y2="${y}" stroke="${C.azul}" stroke-width="1"/>`;
  s += `<circle cx="${qx + qw / 2 + 2}" cy="152" r="6.5" fill="${C.rojo}"/><circle cx="${qx + qw / 2}" cy="150" r="1.8" fill="${C.surf}" fill-opacity="0.7"/>`;
  s += `<rect x="${qx - 6}" y="96" width="${qw + 12}" height="13" rx="2" fill="url(#metal)" stroke="${C.gris}"/>`;
  s += `<rect x="${qx + 2}" y="76" width="${qw - 4}" height="21" rx="3" fill="${C.pizarra}"/>`;
  for (let x = qx + 5; x < qx + qw - 3; x += 4) s += `<line x1="${x}" y1="79" x2="${x}" y2="94" stroke="${C.gris}" stroke-width="1.2"/>`;
  s += texto(298, 140, t('Caudalímetro', 'Flow meter'), { peso: 600 });
  s += texto(298, 158, '(L/min)', { color: C.muted });
  s += texto(208, yR + 40, t('Regulador', 'Regulator'), { peso: 600, ancla: 'middle' });

  // ---------- tramo corto, electroválvula y espigas
  const yV = 272;
  s += pua(292, yR + 6, 1, 26, 10);
  s += pua(404, yV, -1, 32, 10);
  s += hex(404, yV, 12, 24) + rosca(416, yV, 12, 16);
  s += rosca(506, yV, 12, 16) + hex(518, yV, 12, 24);
  s += pua(530, yV, 1, 32, 10);
  // cuerpo y bobina
  s += sombra(`<rect x="428" y="${yV - 24}" width="78" height="48" rx="6" fill="url(#metal)" stroke="${C.gris}" stroke-width="1.2"/>`);
  s += puntaFlecha(490, yV + 13, 0, C.muted, 7) + `<path d="M446 ${yV + 13}H484" stroke="${C.muted}" stroke-width="2"/>`;
  s += sombra(`<rect x="445" y="176" width="44" height="${yV - 24 - 176}" rx="6" fill="${C.pizarra}"/>`);
  s += `<rect x="451" y="194" width="32" height="26" rx="3" fill="${C.surf}" fill-opacity="0.9"/>`;
  s += texto(467, 212, 'NC', { tam: 13, peso: 700, ancla: 'middle' });
  s += `<rect x="459" y="166" width="16" height="11" rx="2" fill="url(#metal)" stroke="${C.gris}"/>`;
  s += texto(467, 322, t('Electroválvula', 'Solenoid valve'), { peso: 600, ancla: 'middle' });
  s += texto(467, 340, t('normal cerrada', 'normally closed'), { color: C.muted, ancla: 'middle' });
  // mangueras con su abrazadera
  s += sombraCable(manguera(`M302 ${yR + 6} C350 ${yR + 6} 340 ${yV} 392 ${yV}`) + abrazadera(309, yR + 6, 15) + abrazadera(384, yV, 15));
  s += sombraCable(manguera(`M542 ${yV} H842`) + abrazadera(552, yV, 15) + puntaFlecha(866, yV, 0, C.gris, 18));
  s += texto(346, 316, t('Tramo corto', 'Short run'), { peso: 600, ancla: 'middle' });
  s += texto(842, yV - 18, t('Manguera a la sala', 'Hose to the room'), { peso: 600, ancla: 'end' });

  // ---------- eléctrico: bobina › contacto de la alarma › salida de la Potencia
  s += sombraCable(cablePlano(`M467 166 V112 H600`, 'gris', 4) + cablePlano(`M742 112 H770`, 'gris', 4));
  s += sombra(`<rect x="600" y="86" width="142" height="52" rx="9" fill="${C.surf}" stroke="${C.borde}" stroke-width="1.2"/>`);
  s += texto(671, 108, t('Contacto de la', 'CO₂ alarm'), { peso: 600, ancla: 'middle' });
  s += texto(671, 126, t('alarma, en serie', 'contact, in series'), { peso: 600, ancla: 'middle' });
  s += sombra(`<rect x="770" y="86" width="106" height="52" rx="9" fill="url(#chapa)" stroke="${C.borde}" stroke-width="1.2"/>`);
  s += texto(823, 108, t('Potencia', 'Power node'), { peso: 700, ancla: 'middle' });
  s += texto(823, 126, t('Una salida', 'One output'), { color: C.muted, ancla: 'middle' });

  // ---------- agua con jabón en cada unión
  for (const [x, y] of [[156, 194], [296, 200], [398, 249], [520, 247], [546, 247]]) s += burbujas(x, y);

  // ---------- la espiga, de cerca
  const zx = 572, zy = 360, zw = 304, zh = 236;
  s += `<circle cx="532" cy="${yV}" r="26" fill="none" stroke="${C.acc}" stroke-width="1.6" stroke-dasharray="4 3"/>`;
  s += `<path d="M548 ${yV + 20} L${zx + 30} ${zy}" stroke="${C.acc}" stroke-width="1.4" stroke-dasharray="4 3"/>`;
  s += sombra(`<rect x="${zx}" y="${zy}" width="${zw}" height="${zh}" rx="12" fill="${C.surf}" stroke="${C.acc}" stroke-width="1.4"/>`);
  s += texto(zx + 16, zy + 28, t('Espiga, de cerca', 'Barb fitting, close up'), { tam: 14, peso: 700 });
  const k = 2.6, ey = zy + 120;
  const x0 = zx + 26;                                    // puerto de la válvula, cortado
  s += `<rect x="${x0 - 14}" y="${ey - 34}" width="22" height="68" rx="3" fill="url(#metal)" stroke="${C.gris}"/>`;
  s += rosca(x0 + 8, ey, 34, 15 * k * 0.85, k * 0.75);
  // cinta de teflón en la rosca (blanca)
  s += `<rect x="${x0 + 10}" y="${ey - 18}" width="28" height="36" rx="3" fill="${C.surf}" fill-opacity="0.8" stroke="${C.claro}"/>`;
  for (let i = 0; i < 4; i++) s += `<line x1="${x0 + 14 + 7 * i}" y1="${ey - 18}" x2="${x0 + 10 + 7 * i}" y2="${ey + 18}" stroke="${C.borde}" stroke-width="1"/>`;
  s += hex(x0 + 42, ey, 30, 60);
  s += pua(x0 + 72, ey, 1, 96, 30, k * 0.9, 4);
  // manguera calzada en la mitad de la púa, con la abrazadera
  s += `<path d="M${x0 + 120} ${ey - 21} H${zx + zw - 14} M${x0 + 120} ${ey + 21} H${zx + zw - 14}" stroke="${C.gris}" stroke-width="4"/>`;
  s += `<rect x="${x0 + 120}" y="${ey - 19}" width="${zx + zw - 14 - x0 - 120}" height="38" fill="${C.claro}" fill-opacity="0.75"/>`;
  s += abrazadera(x0 + 150, ey, 50, 1.8);
  // rótulos de la espiga
  s += `<path d="M${x0 + 24} ${ey + 24} V${ey + 52}" stroke="${C.line}" stroke-width="1.2"/>`;
  s += texto(x0 - 6, ey + 70, t('Rosca NPT,', 'NPT thread,'), { peso: 600 });
  s += texto(x0 - 6, ey + 88, t('con teflón', 'with PTFE tape'), { color: C.muted });
  s += `<path d="M${x0 + 96} ${ey - 16} V${ey - 46}" stroke="${C.line}" stroke-width="1.2"/>`;
  s += texto(x0 + 96, ey - 52, t('Púa', 'Barb'), { peso: 600, ancla: 'middle' });
  s += `<path d="M${x0 + 168} ${ey + 28} V${ey + 52}" stroke="${C.line}" stroke-width="1.2"/>`;
  s += texto(x0 + 168, ey + 70, t('Abrazadera', 'Hose clamp'), { peso: 600, ancla: 'middle' });
  s += texto(x0 + 226, ey - 30, t('Manguera', 'Hose'), { peso: 600, ancla: 'middle' });
  s += texto(zx + 12, ey - 44, t('Válvula', 'Valve'), { color: C.muted });

  // ---------- nota de las pérdidas
  s += nota({ x: 232, y: 486, w: 316, h: 98, lineas: [
    t('Agua con jabón en cada unión:', 'Soapy water on every joint:'),
    t('si hace burbujas, cerrás la llave,', 'if it bubbles, close the valve,'),
    t('ajustás y probás de nuevo.', 'tighten and test again.'),
    t('La llave se abre despacio, de costado.', 'Open the valve slowly, from the side.')] });
  s += burbujas(452, 504);

  s += pie({ ancho: W, alto: H, fuentes: t('Lección 15 · Garrafa, regulador y caudal; PUESTA-EN-MARCHA §1.8. No a escala.',
    'Lesson 15 · Gas cylinder, regulator and flow rate; PUESTA-EN-MARCHA §1.8. Not to scale.') });
  return lienzo({ ancho: W, alto: H, titulo: t('La cadena del CO₂, de la garrafa a la sala', 'The CO₂ chain, from the cylinder to the room'),
    alt: t('Garrafa sujeta a la pared con su llave manual, regulador con reloj y caudalímetro, tramo corto de manguera, electroválvula normal cerrada conectada a una salida de la Potencia a través del contacto de la alarma, espiga con rosca NPT y púa, y manguera con abrazadera hacia la sala',
      'CO₂ cylinder strapped to the wall with its hand valve, regulator with gauge and flowmeter, short hose run, normally closed solenoid valve wired to an output of the Power node through the alarm contact, barb fitting with NPT thread and barb, and clamped hose to the room') }, s);
});
