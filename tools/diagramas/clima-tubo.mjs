// El tubo aspirado del Clima, en corte: SHT, SCD, ESP32, cooler y BH1750, y la boca vista de arriba.
// Estilo C (ilustración plana). node tools/diagramas/clima-tubo.mjs
import { C, t, guardar, lienzo, pie, pieAlto, texto, devkit, cablePlano, curva, sombra, sombraCable, r1, llamada } from './estilo.mjs';

// Flecha: trazo d que termina en (x, y) con dirección ang (grados, 0 = derecha, 90 = abajo).
function flecha(d, x, y, ang, col = C.azul, w = 2.6) {
  const a = (ang * Math.PI) / 180, L = 11, A = 0.45;
  const p = (s) => `${r1(x - L * Math.cos(a + s))} ${r1(y - L * Math.sin(a + s))}`;
  return `<path d="${d}" fill="none" stroke="${col}" stroke-width="${w}" stroke-linecap="round"/>` +
    `<path d="M${p(A)} L${x} ${y} L${p(-A)} Z" fill="${col}" stroke="${col}" stroke-width="1.5" stroke-linejoin="round"/>`;
}

guardar('clima-tubo', 'guias/img/clima-tubo', () => {
  const W = 800, H = 572 + pieAlto();
  const MM = 3;                                // px por mm, en lo ancho
  const TX = 250, TW = 40 * MM, PARED = 2.5 * MM, CX = TX + TW / 2;
  const TY = 136, TB = 494;                    // boca de arriba y de abajo
  const XL = 404;                              // columna de rótulos
  let s = '';

  // ===== tubo en corte =====
  s += `<rect x="${TX + PARED}" y="${TY}" width="${TW - 2 * PARED}" height="${TB - TY}" fill="${C.bg}"/>`;
  for (const x of [TX, TX + TW - PARED]) s += `<rect x="${x}" y="${TY}" width="${PARED}" height="${TB - TY}" fill="${C.surf}" stroke="${C.borde}" stroke-width="1.2"/>`;

  // ===== cooler, adentro de la boca de arriba =====
  const KW = 30 * MM, KH = 10 * MM, KX = CX - KW / 2;
  s += `<rect x="${KX}" y="${TY}" width="${KW}" height="${KH}" rx="3" fill="${C.pizarra}"/>`;
  s += `<rect x="${KX + 8}" y="${TY + 5}" width="${KW - 16}" height="${KH - 10}" rx="2" fill="${C.ink}"/>`;
  for (let i = 0; i < 5; i++) { const x = KX + 16 + i * 14; s += `<path d="M${x} ${TY + 7}L${x + 8} ${TY + KH - 7}" stroke="${C.muted}" stroke-width="3" stroke-linecap="round"/>`; }

  // ===== BH1750, afuera, unos mm arriba del cooler =====
  const BY = TY - 22;
  s += `<rect x="${CX - 30}" y="${BY}" width="60" height="6" rx="1.5" fill="${C.violeta}"/>`;
  s += `<rect x="${CX - 6}" y="${BY - 5}" width="12" height="5" rx="1" fill="${C.ink}"/>`;
  for (const dx of [-24, 24]) s += `<path d="M${CX + dx} ${BY + 6}V${TY}" stroke="${C.line}" stroke-width="1.6"/>`;

  // ===== ESP32 (devkit a escala de 1/2: 84 px = 28 mm) =====
  const DX = CX - 42, DY = 184, DE = 0.5, DB = DY + 326 * DE;
  s += `<g transform="translate(${DX} ${DY}) scale(${DE})">${devkit(0, 0).svg}</g>`;

  // ===== sensores colgados de su cable =====
  const SHT = { x: TX + 18, y: 438, w: 34 }, SCD = { x: CX + 8, y: 380, w: 38 };
  s += sombraCable(
    cablePlano(`M${DX + 6} ${DY + 126}V${DB + 6}` + curva(DX + 6, DB + 6, SHT.x + 17, SHT.y - 6, 30, -26).replace(/^M[^C]+/, ''), 'negro', 3) +
    cablePlano(`M${DX + 78} ${DY + 133}V${DB + 4}` + curva(DX + 78, DB + 4, SCD.x + 19, SCD.y - 14, 12, -12).replace(/^M[^C]+/, ''), 'negro', 3));
  s += sombra(`<rect x="${SHT.x}" y="${SHT.y - 6}" width="${SHT.w}" height="11" rx="2" fill="${C.acc}"/>` +
    `<rect x="${SHT.x + 13}" y="${SHT.y + 5}" width="8" height="4" fill="${C.ink}"/>`);
  s += sombra(`<rect x="${SCD.x}" y="${SCD.y}" width="${SCD.w}" height="7" rx="2" fill="${C.acc}"/>` +
    `<rect x="${SCD.x + 5}" y="${SCD.y - 14}" width="${SCD.w - 10}" height="14" rx="2" fill="${C.ink}"/>`);

  // 3-5 cm de la placa a los sensores
  const XB = TX - 14;
  s += `<path d="M${XB + 6} ${DB}H${XB}V${SHT.y}H${XB + 6}" fill="none" stroke="${C.muted}" stroke-width="1.4"/>`;
  s += texto(XB - 8, (DB + SHT.y) / 2 + 5, '3-5 cm', { peso: 600, ancla: 'end' });

  // ===== aire =====
  for (const dx of [-24, 24]) s += flecha(`M${CX + dx} ${TB + 56}V${TB + 10}`, CX + dx, TB + 8, -90);
  s += texto(CX + 50, TB + 40, t('El aire entra por abajo', 'Air comes in from below'), { color: C.azul });
  s += flecha(`M${CX - 20} ${TY - 8} Q${CX - 50} ${TY - 8} ${CX - 76} ${TY - 26}`, CX - 78, TY - 27, -145);
  s += flecha(`M${CX + 20} ${TY - 8} Q${CX + 50} ${TY - 8} ${CX + 76} ${TY - 26}`, CX + 78, TY - 27, -35);

  // ===== rótulos =====
  const rot = (y, l1, l2, col = C.ink) => texto(XL + 6, y, l1, { color: col, peso: 600 }) + (l2 ? texto(XL + 6, y + 19, l2, { color: C.muted }) : '');
  s += `<path d="M${CX + 31} ${BY + 3}L${CX + 46} 92H${XL}" fill="none" stroke="${C.line}" stroke-width="1"/><circle cx="${CX + 31}" cy="${BY + 3}" r="2.2" fill="${C.line}"/>` + rot(97, t('BH1750, afuera, arriba del cooler', 'BH1750, outside, above the cooler'), t('Tiene que ver la luz.', 'It has to see the light.'));
  s += llamada(KX + KW, TY + 15, XL, TY + 32) + rot(TY + 37, t('Cooler de 5 V, 30×30, adentro de la boca', '5 V cooler, 30×30, inside the opening'), t('Chupa hacia arriba.', 'It pulls upward.'));
  s += llamada(DX + 80, DY + 100, XL, DY + 100) + rot(DY + 105, t('ESP32, después de los sensores', 'ESP32, after the sensors'), t('Su calor sale por arriba.', 'Its heat leaves through the top.'));
  s += llamada(SCD.x + SCD.w, SCD.y - 4, XL) + rot(SCD.y + 1, t('SCD (CO₂), si lo tenés: después del SHT', 'SCD (CO₂), if you have one: after the SHT'));
  s += llamada(SHT.x + SHT.w, SHT.y, XL) + rot(SHT.y + 5, t('SHT: primero en el camino del aire', 'SHT: first in the airflow'));

  s += texto(24, 470, t('Tubo de PVC de 40 mm', '40 mm PVC tube'), { peso: 600 });
  s += texto(24, 489, t('34-36 mm por dentro;', '34-36 mm inside;'), { color: C.muted });
  s += texto(24, 508, t('blanco o con cinta', 'white or wrapped'), { color: C.muted });
  s += texto(24, 527, t('de aluminio', 'in aluminum tape'), { color: C.muted });

  // ===== la boca, vista de arriba (misma escala) =====
  {
    const ox = 118, oy = 186, Ri = 17.5 * MM, Re = 20 * MM, h = 15 * MM, a = 9 * MM;
    s += texto(ox, 100, t('La boca, vista de arriba', 'The opening, from above'), { peso: 600, ancla: 'middle' });
    s += `<circle cx="${ox}" cy="${oy}" r="${(Ri + Re) / 2}" fill="none" stroke="${C.surf}" stroke-width="${Re - Ri}"/>`;
    s += `<circle cx="${ox}" cy="${oy}" r="${Re}" fill="none" stroke="${C.borde}" stroke-width="1.2"/><circle cx="${ox}" cy="${oy}" r="${Ri}" fill="${C.bg}" stroke="${C.borde}" stroke-width="1.2"/>`;
    const v = [[h, a], [a, h], [-a, h], [-h, a], [-h, -a], [-a, -h], [a, -h], [h, -a]];
    s += `<path d="M${v.map(([x, y]) => `${ox + x} ${oy + y}`).join(' L')} Z" fill="${C.pizarra}"/>`;
    s += `<circle cx="${ox}" cy="${oy}" r="${13 * MM}" fill="${C.ink}"/>`;
    for (let i = 0; i < 5; i++) s += `<ellipse cx="${ox + 22}" cy="${oy}" rx="15" ry="7.5" fill="${C.muted}" transform="rotate(${i * 72 - 18} ${ox} ${oy}) rotate(28 ${ox + 22} ${oy})"/>`;
    // lo que se corta: las cuatro esquinas, que no entran
    for (const [sx, sy] of [[1, 1], [-1, 1], [-1, -1], [1, -1]]) s += `<path d="M${ox + sx * h} ${oy + sy * a}V${oy + sy * h}H${ox + sx * a}" fill="none" stroke="${C.danger}" stroke-width="1.4" stroke-dasharray="3 2.5"/>`;
    s += `<circle cx="${ox}" cy="${oy}" r="10" fill="${C.pizarra}" stroke="${C.muted}"/>`;
    s += texto(ox, 276, t('Esquinas del marco cortadas:', 'Frame corners cut off:'), { ancla: 'middle' });
    s += texto(ox, 295, t('entra justo', 'it fits snugly'), { ancla: 'middle' });
  }

  s += pie({
    ancho: W, alto: H,
    fuentes: t('PINOUT de Clima › Tubo aspirado. No a escala, salvo lo ancho del tubo, el cooler y el devkit.',
      'Climate sensor PINOUT › Aspirated tube. Not to scale, except the widths of the tube, cooler and devkit.'),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('El tubo aspirado del Clima, de abajo hacia arriba', 'The Climate sensor aspirated tube, from bottom to top'),
    alt: t('El tubo aspirado: SHT abajo, SCD, ESP32, cooler adentro, en la boca de arriba y BH1750 afuera',
      'The aspirated tube: SHT at the bottom, SCD, ESP32, cooler inside the top opening and BH1750 outside'),
  }, s);
});
